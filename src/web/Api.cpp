// The setup app's JSON API (docs/SETUP_API.md): state, settings, layout, preview, checks, personal
// data (stage 4), device actions. Served in setup mode (hotspot) and in edit mode on the home
// network (session from the code on the screen).
#include "Api.h"
#include "../core/RealTime.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>

#include <memory>
#include <new>
#include <WiFi.h>

#include "../../app.h"
#include "../core/CrashTrail.h"
#include "../core/DataStore.h"
#include "../services/CalendarLinks.h"
#include "../core/AppState.h"
#include "../core/ConfigManager.h"
#include "../core/ConfigValidation.h"
#include "../services/SchoolHolidays.h"
#include "../core/LogBuffer.h"
#include "../core/PowerPlan.h"
#include "../core/ProfileStore.h"
#include "../core/GiftMode.h"
#include <esp_wifi.h>
#include "SetupScreen.h"
#include "../ui/QrSvg.h"
#include "../core/Logger.h"
#include "../core/Problems.h"
#include "../core/ServiceState.h"
#include "../core/Timezone.h"
#include "../hardware/BatteryMonitor.h"
#include "../hardware/PinMapping.h"
#include "../hardware/TouchController.h"
#include "../layout/BoxLayout.h"
#include "../layout/Templates.h"
#include "../core/Screens.h"
#include "../personal/UserStore.h"
#include "../services/Fetchers.h"
#include "../ui/Canvas.h"
#include "../update/OtaFlow.h"
#include "../widgets/Dashboard.h"
#include "../widgets/Registry.h"
#include "SetupMode.h"

using i18n::S;
using layouts::WidgetId;

// Every text for people in the answers is in the screen language (tr(), src/i18n/Strings.h).
namespace {

constexpr size_t MAX_BODY = 8 * 1024;
WebServer* srv = nullptr;

// ---------- answers ----------
// Build 99: an answer goes out in pieces of 1 KB, not as one String of its whole length (Diagnostics
// was about 30 KB: a String that grew by reallocation and needed one large free block).
class PieceWriter : public Print {
 public:
  explicit PieceWriter(WebServer* s) : s_(s) {}
  size_t write(uint8_t c) override {
    buf_[n_++] = c;
    if (n_ == sizeof(buf_)) flush();
    return 1;
  }
  size_t write(const uint8_t* p, size_t len) override {
    for (size_t i = 0; i < len; i++) write(p[i]);
    return len;
  }
  void flush() override {
    if (n_) s_->sendContent(reinterpret_cast<const char*>(buf_), n_);
    n_ = 0;
  }

 private:
  WebServer* s_;
  uint8_t buf_[1024];
  size_t n_ = 0;
};

void sendJson(int code, const JsonDocument& doc) {
  srv->sendHeader("Cache-Control", "no-store");
  srv->setContentLength(measureJson(doc));
  srv->send(code, "application/json", "");
  PieceWriter out(srv);
  serializeJson(doc, out);
  out.flush();
}

void sendError(int code, const char* message) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = message;
  sendJson(code, doc);
}

void sendOk(const char* removed = nullptr) {
  JsonDocument doc;
  doc["ok"] = true;
  if (removed && removed[0]) doc["removed"] = removed;
  sendJson(200, doc);
}

void sendOffline() {
  JsonDocument doc;
  doc["ok"] = false;
  doc["offline"] = true;
  doc["error"] = tr(S::ApiOffline);
  sendJson(200, doc);
}

// Every request. Hotspot: only from the hotspot itself (after a Wi-Fi test the device is also in
// the home network, which must not reach the setup without the hotspot password) and for its
// address (no DNS rebinding). Home network: our own address, and a session except for the login.
// Only requests that pass keep setup mode open.
bool allow(bool needSession = true) {
  if (setupKind == SetupKind::Ap) {
    if (!setupFromHotspot()) {
      sendError(403, tr(S::ApiHotspotOnly));
      return false;
    }
  } else if (setupKind == SetupKind::Home) {
    if (!setupHostOk()) {
      sendError(403, tr(S::ApiWrongAddress));
      return false;
    }
    if (needSession && !setupSessionOk()) {
      JsonDocument doc;
      doc["ok"] = false;
      doc["login"] = true;
      sendJson(401, doc);
      return false;
    }
    if (!needSession) return true;  // the login notes activity only when it succeeds
  }
  setupNoteActivity();
  return true;
}

// POST / PUT: JSON only (a page from another site can't send that without a preflight, which the
// device never answers).
bool jsonType() {
  if (srv->header("Content-Type").startsWith("application/json")) return true;
  sendError(415, tr(S::ApiJsonExpected));
  return false;
}

// The body of a POST / PUT, at most MAX_BODY. Copied into `body` (WebServer::arg() returns a
// temporary String: a pointer into it would dangle).
bool readBody(String& body) {
  if (!jsonType()) return false;
  if (!srv->hasArg("plain")) {
    sendError(400, tr(S::ApiEmptyRequest));
    return false;
  }
  body = srv->arg("plain");
  if (body.length() > MAX_BODY) {
    sendError(413, tr(S::ApiTooMuchData));
    return false;
  }
  return true;
}

bool readJson(JsonDocument& doc) {
  String body;
  if (!readBody(body)) return false;
  if (deserializeJson(doc, body) || !doc.is<JsonObject>()) {  // strings are copied into doc
    sendError(400, tr(S::ApiUnreadable));
    return false;
  }
  return true;
}

// ---------- state ----------
// The time for the app: 0 while the clock isn't set.
long appTime(time_t now) { return now > REAL_TIME ? (long)now : 0; }

// The battery percent for the app (-1: no plausible reading): the last reading with Wi-Fi off (the
// radio makes the voltage sag now), live if there's none within 3 hours. quietAt: that reading's time.
int appBatteryPercent(bool& quiet, time_t& quietAt) {
  float qv;
  quiet = hasBatteryPin() && batteryQuiet(qv, quietAt, 3 * 3600);
  if (quiet) return batteryReadingPlausible(qv) ? batteryPercent(qv) : -1;
  return batteryPercentNow();
}

struct ProblemText {
  uint16_t flag;
  const char* key;
  S text;
  S fix;
};
const ProblemText PROBLEM_TEXTS[] = {
    {PROBLEM_WIFI, "wifi", S::PtWifi, S::PfWifi},
    {PROBLEM_TIME, "time", S::PtTime, S::PfTime},
    {PROBLEM_WEATHER, "weather", S::PtWeather, S::PfWeather},
    {PROBLEM_STOCKS, "stocks", S::PtStocks, S::PfStocks},
    {PROBLEM_CALENDAR, "calendar", S::PtCalendar, S::PfCalendar},
    {PROBLEM_PRINTER, "printer", S::PtPrinter, S::PfPrinter},
    {PROBLEM_PRINTER_CODE, "printer_code", S::PtPrinterCode, S::PfPrinterCode},
    {PROBLEM_MAKERWORLD, "makerworld", S::PtMakerWorld, S::PfMakerWorld},
    {PROBLEM_TRACKING, "tracking", S::PtTracking, S::PfTracking},
    {PROBLEM_FLIGHT, "flight", S::PtFlight, S::PfFlight},
    {PROBLEM_BIRTHDAYS, "birthdays", S::PtBirthdays, S::PfBirthdays},
};

// The layout engine's errors (src/layout/BoxLayout.h) for people.
const char* boxErrorText(layouts::BoxError e) {
  using layouts::BoxError;
  switch (e) {
    case BoxError::None: return "";
    case BoxError::Empty: return tr(S::BoxEmpty);
    case BoxError::TooMany: return tr(S::BoxTooMany);
    case BoxError::Outside: return tr(S::BoxOutside);
    case BoxError::Overlap: return tr(S::BoxOverlap);
    case BoxError::Gap: return tr(S::BoxGap);
    case BoxError::Duplicate: return tr(S::BoxDuplicate);
    case BoxError::TooSmall: return tr(S::BoxTooSmall);
    case BoxError::UnknownWidget: return tr(S::BoxUnknownWidget);
  }
  return tr(S::BoxInvalid);
}

// Names of the editor's starting points (src/layout/Templates.h keys).
const char* templateName(const layouts::Template& t) {
  if (!strcmp(t.key, "planner")) return tr(S::TplPlanner);
  if (!strcmp(t.key, "minimal")) return tr(S::TplMinimal);
  if (!strcmp(t.key, "technical")) return tr(S::TplTechnical);
  if (!strcmp(t.key, "personal")) return tr(S::TplPersonal);
  return t.name;
}

void secret(JsonObject o, const char* key, const char* value) { o[key].to<JsonObject>()["set"] = value[0] != '\0'; }

void secretLink(JsonObject o, const char* value) {
  o["set"] = value[0] != '\0';
  if (value[0]) {  // the host only: the rest of a private link works like a password
    const char* host = strstr(value, "://");
    host = host ? host + 3 : value;
    o["hint"] = String(host).substring(0, strcspn(host, "/:?"));
  }
}

void addBoxes(JsonArray arr, const layouts::BoxLayout& l) {
  for (int i = 0; i < l.count; i++) {
    JsonObject b = arr.add<JsonObject>();
    b["c"] = l.boxes[i].c;
    b["r"] = l.boxes[i].r;
    b["w"] = l.boxes[i].w;
    b["h"] = l.boxes[i].h;
    if (l.boxes[i].widget < 0) b["widget"] = nullptr;
    else b["widget"] = layouts::WIDGET_KEYS[l.boxes[i].widget];
  }
}

void handleState() {
  if (!allow()) return;
  JsonDocument doc;
  JsonObject dev = doc["device"].to<JsonObject>();
  dev["name"] = device_name[0] ? device_name : "Dashboard";
  dev["version"] = FW_VERSION;
  dev["build"] = FW_BUILD;
  dev["variant"] = FW_VARIANT;
  dev["mode"] = setupKind == SetupKind::Home ? "home" : "ap";
  dev["firstRun"] = wifi_ssid[0] == '\0';
  dev["gift"] = gift_pending;  // stage 9: the app's guide shows only the WLAN step
  dev["repo"] = OTA_REPO;  // stage 9: the app's link to the guide
  {
    bool quiet;
    time_t qat;
    dev["battery"] = appBatteryPercent(quiet, qat);
    if (quiet) dev["batteryAt"] = (long)qat;
    else dev["batteryAt"] = nullptr;
  }
  dev["usb"] = usbPowered();  // a computer's USB (a charger isn't seen); stage 10: was always false
  JsonObject wifi = dev["wifi"].to<JsonObject>();
  wifi["ssid"] = wifi_ssid;
  wifi["connected"] = setupOnline();
  wifi["rssi"] = setupOnline() ? WiFi.RSSI() : 0;
  time_t now = time(nullptr);
  dev["time"] = appTime(now);
  JsonArray probs = dev["problems"].to<JsonArray>();
  for (const ProblemText& p : PROBLEM_TEXTS) {
    if (!(problems & p.flag)) continue;
    JsonObject o = probs.add<JsonObject>();
    o["key"] = p.key;
    o["text"] = tr(p.text);
    o["fix"] = tr(p.fix);
  }
  {
    Preferences prefs;
    prefs.begin("config", true);
    String result = prefs.getString("ota_result", "");
    prefs.end();
    if (result.length()) dev["lastUpdate"] = result;
    else dev["lastUpdate"] = nullptr;
  }
  if (otaAvailBuild > FW_BUILD) dev["updateAvailable"] = otaAvailVersion;
  else dev["updateAvailable"] = nullptr;

  layouts::Result current = loadLayout();
  if (current.fellBack) dev["layoutFallback"] = tr(S::ApiLayoutFallback);
  else dev["layoutFallback"] = nullptr;
  // Stage 7: the school holiday link used when school_url is empty (the app shows it as placeholder).
  char schoolDefault[160];
  if (school::feedUrl(schoolDefault, sizeof(schoolDefault), OTA_REPO, holiday_state, "")) dev["schoolDefault"] = schoolDefault;
  else dev["schoolDefault"] = nullptr;

  JsonObject s = doc["settings"].to<JsonObject>();
  s["device_name"] = device_name;
  s["wifi_ssid"] = wifi_ssid;
  secret(s, "wifi_pass", wifi_pass);
  s["timezone"] = device_timezone;
  s["weather_loc"] = weather_location;
  s["stocks"] = stock_symbols;
  JsonArray ics = s["ics"].to<JsonArray>();
  for (int i = 0; i < ICS_MAX_FEEDS; i++) secretLink(ics.add<JsonObject>(), ics_urls[i]);
  secretLink(s["bday_url"].to<JsonObject>(), bday_url);
  secretLink(s["waste_url"].to<JsonObject>(), waste_url);  // stage 10: the town's pickup calendar
  // Stage 7: holidays, school holidays (a public link, not a secret), month marks, calendar birthdays.
  s["holiday_state"] = holiday_state;
  s["holidays_on"] = holidays_on;
  s["school_on"] = school_on;
  s["school_url"] = school_url;
  JsonArray icsMonth = s["ics_month"].to<JsonArray>();
  for (int i = 0; i < ICS_MAX_FEEDS; i++) icsMonth.add((ics_month_mask & (1 << i)) != 0);
  // Stage 8: per link its name (not a secret: shown in the app and on the screen) and how often it is read.
  JsonArray icsNames = s["ics_names"].to<JsonArray>();
  JsonArray icsEvery = s["ics_every"].to<JsonArray>();
  for (int i = 0; i < ICS_MAX_FEEDS; i++) {
    icsNames.add(ics_names[i]);
    icsEvery.add(ics_every[i]);
  }
  s["cal_birthdays"] = cal_birthdays;
  secret(s, "pkge_key", pkge_api_key);
  secret(s, "adb_key", aerodatabox_key);
  s["mqtt_ip"] = mqtt_ip;
  s["mqtt_sn"] = mqtt_sn;
  secret(s, "mqtt_pass", mqtt_pass);
  s["mqtt_port"] = mqtt_port;
  s["printer_name"] = printer_name;
  s["printer_merge"] = printer_merge;  // stage 8: who takes a switched-off printer's box ("" = automatic)
  s["printer_idle"] = printer_idle;    // stage 8: idle with a MakerWorld id: 0 = MakerWorld, 1 = the printer
  // Stage 8 part C: several screens and the night sleep screen.
  s["screen_count"] = screen_count;
  s["sleep_on"] = sleep_on;
  s["picture_on"] = picture_on;  // part D: the privacy screen shows the picture of the day
  {
    JsonArray layouts = s["screen_layouts"].to<JsonArray>();
    for (int i = 0; i < 3; i++) layouts.add(!strcmp(screen_layout[i], "sleep") ? "privacy" : screen_layout[i]);
    JsonArray names = s["screen_names"].to<JsonArray>();
    for (int i = 0; i < 4; i++) names.add(screen_names[i]);
    screens::Window w[screens::MAX_SCREENS];
    screens::parseWindows(screen_windows, w);
    JsonArray wins = s["screen_windows"].to<JsonArray>();
    for (int i = 0; i < screens::MAX_SCREENS; i++) {
      char b[16];
      screens::formatWindow(w[i], b, sizeof(b));
      wins.add(b);
    }
  }
  s["makerworld_uid"] = makerworld_uid;
  s["ota_auto"] = otaAutoInstall;
  s["ota_beta"] = otaBeta;
  s["clock_24h"] = clock_24h;
  s["clock_interval"] = clock_interval;
  // Stage 8: how often each data type loads (minutes; the clock interval caps it).
  s["interval_weather"] = data_interval[0];
  s["interval_stocks"] = data_interval[1];
  s["interval_calendar"] = data_interval[2];
  s["interval_tracking"] = data_interval[3];
  s["quiet_enabled"] = quiet_on;
  char hm[8];
  power::formatHm(quiet_from, hm, sizeof(hm));
  s["quiet_from"] = hm;
  power::formatHm(quiet_to, hm, sizeof(hm));
  s["quiet_to"] = hm;
  s["battery_mah"] = battery_mah;
  s["lang"] = i18n::langCode(ui_lang);
  s["pin_preset"] = pinPresetValue(activePinPreset);
  JsonObject pins = s["pins"].to<JsonObject>();
  pins["epd_cs"] = customPins.epdCs;
  pins["epd_dc"] = customPins.epdDc;
  pins["epd_rst"] = customPins.epdRst;
  pins["epd_busy"] = customPins.epdBusy;
  pins["epd_sck"] = customPins.epdSck;
  pins["epd_mosi"] = customPins.epdMosi;
  pins["display_power"] = customPins.displayPower;
  pins["battery"] = customPins.battery;
  pins["demo_button"] = customPins.demoButton;

  JsonArray presets = doc["pinPresets"].to<JsonArray>();
  const PinPreset all[] = {PinPreset::Esp32C6Default, PinPreset::Esp32C6SuperMini, PinPreset::Esp32Waveshare,
                           PinPreset::Esp32Default, PinPreset::Custom};
  for (PinPreset p : all) {
    JsonObject o = presets.add<JsonObject>();
    o["key"] = pinPresetValue(p);
    o["name"] = p == PinPreset::Custom ? tr(S::PinsCustom) : pinPresetLabel(p);
  }

  JsonArray states = doc["holidayStates"].to<JsonArray>();
  for (int i = 0; i < holidays::STATE_COUNT; i++) {
    JsonObject o = states.add<JsonObject>();
    o["key"] = holidays::stateTable()[i].code;
    o["name"] = holidays::stateTable()[i].name;
  }

  // The layout of screen 1, and (build 90) of screens 2-4 in the same form for the editor.
  auto layoutState = [&](JsonObject lay, const char* tplKey, const char* boxStr) {
    lay["template"] = tplKey;
    layouts::BoxLayout boxes;
    bool custom = strcmp(tplKey, "custom") == 0 && layouts::parseBoxes(boxStr, boxes);
    const layouts::Template& tpl = layouts::templateByKey(tplKey);
    if (!custom && !tpl.pixels) boxes = layouts::boxesFromResult(layouts::buildLayout(tpl, enabledWidgets()));
    if (!custom && tpl.pixels) {
      boxes = layouts::BoxLayout{};
      lay["template"] = tpl.key;
    }
    lay["statusBar"] = boxes.count ? boxes.statusBar : true;
    addBoxes(lay["boxes"].to<JsonArray>(), boxes);
    JsonArray show = lay["show"].to<JsonArray>();
    for (int w = 2; w < layouts::WIDGET_COUNT; w++)
      if (widget_show_mask & layouts::widgetBit(static_cast<WidgetId>(w))) show.add(layouts::WIDGET_KEYS[w]);
  };
  layoutState(doc["layout"].to<JsonObject>(), layout_template, layout_boxes);
  JsonArray extraScreens = doc["screens"].to<JsonArray>();
  for (int i = 0; i < 3; i++) {
    JsonObject o = extraScreens.add<JsonObject>();
    const char* spec = screen_layout[i];
    if (!strcmp(spec, "privacy") || !strcmp(spec, "sleep")) o["privacy"] = true;
    else if (!strncmp(spec, "v1;", 3)) layoutState(o, "custom", spec);
    else layoutState(o, spec[0] ? spec : "planner", "");
  }

  uint16_t configured = configuredWidgets();
  JsonArray widgets = doc["widgets"].to<JsonArray>();
  for (int w = 1; w < layouts::WIDGET_COUNT; w++) {
    WidgetId id = static_cast<WidgetId>(w);
    JsonObject o = widgets.add<JsonObject>();
    o["key"] = layouts::WIDGET_KEYS[w];
    o["name"] = tr(widgetInfo(id).name);
    o["minW"] = layouts::limitsOf(id).minCols;
    o["minH"] = layouts::limitsOf(id).minRows;
    bool ok = configured & layouts::widgetBit(id);
    o["configured"] = ok;
    o["hint"] = ok ? "" : tr(widgetInfo(id).hint);
  }

  JsonArray structures = doc["structures"].to<JsonArray>();
  for (int t = 0; t < layouts::TEMPLATE_COUNT; t++) {
    const layouts::Template& tt = layouts::TEMPLATES[t];
    if (tt.pixels) continue;
    JsonObject o = structures.add<JsonObject>();
    o["key"] = tt.key;
    o["name"] = templateName(tt);
    addBoxes(o["boxes"].to<JsonArray>(),
             layouts::boxesFromResult(layouts::buildLayout(tt, layouts::ALL_WIDGETS)));
  }

  // Power (stage 6): the note shown now and the battery life estimate for each clock choice.
  JsonObject pw = doc["power"].to<JsonObject>();
  {
    // Setup / edit mode doesn't run the wake's power decision: the same decision for "now".
    power::Inputs pin;
    pin.minuteOfDay = localMinuteOfDay(time(nullptr));
    pin.clockInterval = clock_interval;
    pin.quietOn = quiet_on;
    pin.quietFrom = quiet_from;
    pin.quietTo = quiet_to;
    bool quiet;
    time_t qat;
    pin.batteryPct = appBatteryPercent(quiet, qat);
    pin.usb = usbPowered();
    pin.buttonWake = true;  // the screen shows the dashboard now
    power::Plan pp = power::decide(pin);
    if (pp.night) pp.mode = power::Mode::Night;
    char note[48];
    power::note(pp, clock_interval, quiet_to, note, sizeof(note), ui_lang);
    pw["note"] = note;
    pw["saver"] = pp.saverOn;
    pw["night"] = pp.night;
    pw["stepMin"] = pp.stepMin;
  }
  double qh = power::quietHours(quiet_on, quiet_from, quiet_to);
  // Stage 8 (C5): scaled by the use the device measured itself (BatteryRate.h), when there is one.
  const battrate::Rate measured = batteryMeasuredRate();
  const int measuredAt = measured.interval ? measured.interval : clock_interval;
  // Stage 10: the model at the measured stretch's quiet hours (older history: today's setting).
  const double measuredQh = measured.quietMin >= 0 ? measured.quietMin / 60.0 : qh;
  const double factor = battrate::calibration(measured, power::estimateDays(measuredAt, measuredQh, battery_mah));
  if (measured.valid) {
    char note[120];
    char pct[16];
    snprintf(pct, sizeof(pct), "%.1f", measured.pctPerDay);
    i18n::localizeNumber(pct, ui_lang);
    snprintf(note, sizeof(note), tr(S::ApiEstimateMeasured), pct, (int)(measured.hours + 0.5));
    pw["estimateNote"] = note;
  } else {
    pw["estimateNote"] = tr(S::ApiEstimateNote);
  }
  pw["measured"] = measured.valid;
  JsonArray est = pw["estimates"].to<JsonArray>();
  double base = power::estimateDays(1, qh, battery_mah) * factor;
  for (int c : power::CLOCK_CHOICES) {
    JsonObject e = est.add<JsonObject>();
    double d = power::estimateDays(c, qh, battery_mah) * factor;
    e["interval"] = c;
    e["days"] = (int)(d + 0.5);
    e["gainPercent"] = (int)((d / base - 1.0) * 100.0 + 0.5);
  }
  pw["daysWithoutQuietHours"] = (int)(power::estimateDays(clock_interval, 0.0, battery_mah) * factor + 0.5);
  pw["daysWithQuietHours"] = (int)(power::estimateDays(clock_interval, power::quietHours(true, quiet_from, quiet_to), battery_mah) * factor + 0.5);

  JsonObject grid = doc["grid"].to<JsonObject>();
  grid["cols"] = layouts::GRID_COLS;
  grid["rows"] = layouts::GRID_ROWS;
  grid["cellW"] = layouts::CELL_W;
  grid["cellH"] = layouts::CELL_H;
  grid["statusH"] = layouts::STATUS_H;
  sendJson(200, doc);
}

// ---------- settings ----------
// A secret field: string = new value, null = remove, missing = keep. Returns false if the value
// is not a string / null.
enum class SecretOp { Keep, Set, Clear, Bad };
SecretOp secretOp(JsonVariantConst v) {
  if (v.isUnbound()) return SecretOp::Keep;
  if (v.isNull()) return SecretOp::Clear;
  if (v.is<const char*>()) return SecretOp::Set;
  return SecretOp::Bad;
}

bool fits(const char* s, size_t cap) { return strlen(s) < cap; }

void copyStr(char* dst, size_t cap, const char* src) {
  strncpy(dst, src ? src : "", cap - 1);
  dst[cap - 1] = '\0';
}

void handleSettings() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  JsonDocument errDoc;
  JsonObject errors = errDoc.to<JsonObject>();
  auto fail = [&](const char* field, const char* text) { errors[field] = text; };

  const bool firstRun = wifi_ssid[0] == '\0';  // before this save
  // 1. Check every field first: nothing is saved if one is wrong.
  char name[CFG_DEVICE_NAME_MAX], ssid[CFG_WIFI_SSID_MAX], tz[CFG_TIMEZONE_MAX], loc[CFG_WEATHER_LOC_MAX],
      stocks[CFG_STOCKS_MAX], ics[ICS_MAX_FEEDS][CFG_ICS_URL_MAX], bday[CFG_ICS_URL_MAX],
      mqttIp[CFG_MQTT_IP_MAX], mqttSn[CFG_MQTT_SN_MAX], pname[CFG_PRINTER_NAME_MAX], mw[CFG_MW_UID_MAX];
  int port = mqtt_port;
  JsonObjectConst o = in.as<JsonObjectConst>();

  auto plainText = [&](const char* key, char* out, size_t cap, const char* current, S label) {
    copyStr(out, cap, current);
    JsonVariantConst v = o[key];
    if (v.isUnbound()) return;
    if (!v.is<const char*>() || !fits(v.as<const char*>(), cap)) {
      char msg[80];
      snprintf(msg, sizeof(msg), tr(S::FieldMaxChars), tr(label), (unsigned)(cap - 1));
      fail(key, msg);
      return;
    }
    copyStr(out, cap, v.as<const char*>());
  };
  // An array of names (screen_names, ics_names): each entry a string that fits, else an error
  // under its field ("screen_names.1"); out holds the current names.
  auto names = [&](const char* key, const char* const* fields, S label, auto& out) {
    if (!o[key].is<JsonArrayConst>()) return;
    JsonArrayConst arr = o[key].as<JsonArrayConst>();
    constexpr int n = sizeof(out) / sizeof(out[0]);
    constexpr size_t cap = sizeof(out[0]);
    for (int i = 0; i < n && i < (int)arr.size(); i++) {
      if (!arr[i].is<const char*>() || !fits(arr[i].as<const char*>(), cap)) {
        char msg[80];
        snprintf(msg, sizeof(msg), tr(S::FieldMaxChars), tr(label), (unsigned)(cap - 1));
        fail(fields[i], msg);
      } else {
        copyStr(out[i], cap, arr[i].as<const char*>());
      }
    }
  };
  plainText("device_name", name, sizeof(name), device_name, S::LabelName);
  plainText("wifi_ssid", ssid, sizeof(ssid), wifi_ssid, S::LabelWifiName);
  plainText("weather_loc", loc, sizeof(loc), weather_location, S::LabelPlace);
  plainText("mqtt_sn", mqttSn, sizeof(mqttSn), mqtt_sn, S::LabelSerial);
  plainText("printer_name", pname, sizeof(pname), printer_name, S::LabelPrinterName);
  // Stage 8 part C: screens (count 1-4, layouts, windows that don't overlap).
  uint8_t scrCount = screen_count;
  char scrNames[4][CFG_SCREEN_NAME_MAX];
  for (int i = 0; i < 4; i++) copyStr(scrNames[i], sizeof(scrNames[i]), screen_names[i]);
  static const char* const SCREEN_NAME_FIELDS[4] = {"screen_names.0", "screen_names.1", "screen_names.2", "screen_names.3"};
  names("screen_names", SCREEN_NAME_FIELDS, S::LabelName, scrNames);
  if (!o["screen_count"].isUnbound()) {
    const int v = o["screen_count"] | 0;
    if (v >= 1 && v <= screens::MAX_SCREENS) scrCount = (uint8_t)v;
    else fail("screen_count", tr(S::ErrScreens));
  }
  char scrLayouts[3][CFG_LAYOUT_BOXES_MAX];
  for (int i = 0; i < 3; i++) copyStr(scrLayouts[i], sizeof(scrLayouts[i]), screen_layout[i]);
  static const char* const LAYOUT_FIELDS[3] = {"screen_layouts.1", "screen_layouts.2", "screen_layouts.3"};
  if (o["screen_layouts"].is<JsonArrayConst>()) {
    JsonArrayConst arr = o["screen_layouts"].as<JsonArrayConst>();
    for (int i = 0; i < 3 && i < (int)arr.size(); i++) {
      const char* v = arr[i] | "";
      layouts::BoxLayout tmp;
      const bool ok = arr[i].is<const char*>() && fits(v, CFG_LAYOUT_BOXES_MAX) &&
                      (!v[0] || !strcmp(v, "privacy") || (!strncmp(v, "v1;", 3) && layouts::parseBoxes(v, tmp)) ||
                       (strncmp(v, "v1;", 3) && !strcmp(layouts::templateByKey(v).key, v)));
      if (ok) copyStr(scrLayouts[i], sizeof(scrLayouts[i]), v);
      else fail(LAYOUT_FIELDS[i], tr(S::ErrScreens));
    }
  }
  char scrWindows[CFG_SCREEN_WINDOWS_MAX];
  copyStr(scrWindows, sizeof(scrWindows), screen_windows);
  if (o["screen_windows"].is<JsonArrayConst>()) {
    JsonArrayConst arr = o["screen_windows"].as<JsonArrayConst>();
    screens::Window w[screens::MAX_SCREENS];
    char joined[CFG_SCREEN_WINDOWS_MAX] = "";
    bool ok = true;
    for (int i = 0; i < screens::MAX_SCREENS; i++) {
      const char* v = i < (int)arr.size() ? (arr[i] | "") : "";
      if (!screens::parseWindow(v, w[i])) ok = false;
      char b[16];
      screens::formatWindow(w[i], b, sizeof(b));
      size_t n = strlen(joined);
      snprintf(joined + n, sizeof(joined) - n, "%s%s", i ? ";" : "", b);
    }
    if (!ok || screens::windowsOverlap(w, scrCount)) fail("screen_windows", tr(S::ErrScreenWindows));
    else copyStr(scrWindows, sizeof(scrWindows), joined);
  }
  char pmerge[CFG_PRINTER_MERGE_MAX];
  copyStr(pmerge, sizeof(pmerge), printer_merge);
  if (!o["printer_merge"].isUnbound()) {
    const char* v = o["printer_merge"] | "";
    bool known = !v[0];
    for (int w = 0; w < layouts::WIDGET_COUNT && !known; w++)
      known = strcmp(v, "status") && strcmp(v, "printer") && !strcmp(v, layouts::WIDGET_KEYS[w]);
    if (!o["printer_merge"].is<const char*>() || !known) fail("printer_merge", tr(S::ErrPrinterMerge));
    else copyStr(pmerge, sizeof(pmerge), v);
  }
  plainText("makerworld_uid", mw, sizeof(mw), makerworld_uid, S::LabelMakerWorld);

  // Power (stage 6).
  int clockInt = clock_interval, qFrom = quiet_from, qTo = quiet_to, batMah = battery_mah;
  if (!o["clock_interval"].isUnbound()) {
    clockInt = o["clock_interval"] | 0;
    if (!power::validClockInterval(clockInt)) fail("clock_interval", tr(S::ErrClockInterval));
  }
  static const char* const INTERVAL_FIELDS[4] = {"interval_weather", "interval_stocks", "interval_calendar",
                                                 "interval_tracking"};
  uint16_t intervals[4];
  for (int i = 0; i < 4; i++) {
    intervals[i] = data_interval[i];
    if (o[INTERVAL_FIELDS[i]].isUnbound()) continue;
    const int v = o[INTERVAL_FIELDS[i]] | 0;
    if (datastore::validInterval(v)) intervals[i] = (uint16_t)v;
    else fail(INTERVAL_FIELDS[i], tr(S::ErrInterval));
  }
  if (!o["quiet_from"].isUnbound() && !power::parseHm(o["quiet_from"] | "", qFrom))
    fail("quiet_from", tr(S::ErrQuietFrom));
  if (!o["quiet_to"].isUnbound() && !power::parseHm(o["quiet_to"] | "", qTo))
    fail("quiet_to", tr(S::ErrQuietTo));
  if (!o["battery_mah"].isUnbound()) {
    batMah = o["battery_mah"] | 0;
    if (batMah < 100 || batMah > 20000) fail("battery_mah", tr(S::ErrBatteryMah));
  }

  copyStr(tz, sizeof(tz), device_timezone);
  if (!o["timezone"].isUnbound() &&
      !normalizeTimezone(o["timezone"] | "", tz, sizeof(tz)))
    fail("timezone", tr(S::ErrTimezone));

  copyStr(stocks, sizeof(stocks), stock_symbols);
  if (!o["stocks"].isUnbound() && !normalizeStockSymbols(o["stocks"] | "", stocks, sizeof(stocks)))
    fail("stocks", tr(S::ErrStocks));

  for (int i = 0; i < ICS_MAX_FEEDS; i++) copyStr(ics[i], sizeof(ics[i]), ics_urls[i]);
  static const char* const ICS_FIELDS[ICS_MAX_FEEDS] = {"ics.0", "ics.1", "ics.2"};
  if (!o["ics"].isUnbound()) {
    JsonArrayConst arr = o["ics"].as<JsonArrayConst>();
    for (int i = 0; i < ICS_MAX_FEEDS && i < (int)arr.size(); i++) {
      SecretOp op = secretOp(arr[i]);
      if (op == SecretOp::Clear) ics[i][0] = '\0';
      else if (op == SecretOp::Set && !validateIcsUrl(arr[i].as<const char*>(), ics[i], sizeof(ics[i])))
        fail(ICS_FIELDS[i], tr(S::ErrLink));
    }
  }
  copyStr(bday, sizeof(bday), bday_url);
  SecretOp bop = secretOp(o["bday_url"]);
  if (bop == SecretOp::Clear) bday[0] = '\0';
  else if (bop == SecretOp::Set && !validateIcsUrl(o["bday_url"].as<const char*>(), bday, sizeof(bday)))
    fail("bday_url", tr(S::ErrLink));
  // Stage 10: the town's pickup calendar, a secret like the calendar links.
  char wasteLink[CFG_ICS_URL_MAX];
  copyStr(wasteLink, sizeof(wasteLink), waste_url);
  SecretOp wop = secretOp(o["waste_url"]);
  if (wop == SecretOp::Clear) wasteLink[0] = '\0';
  else if (wop == SecretOp::Set && !validateIcsUrl(o["waste_url"].as<const char*>(), wasteLink, sizeof(wasteLink)))
    fail("waste_url", tr(S::ErrLink));

  // Stage 7: holidays and school holidays.
  char hState[sizeof(holiday_state)], sUrl[CFG_ICS_URL_MAX];
  copyStr(hState, sizeof(hState), holiday_state);
  if (!o["holiday_state"].isUnbound()) {
    const char* v = o["holiday_state"] | "";
    if (!o["holiday_state"].is<const char*>() || !validStateCode(v)) fail("holiday_state", tr(S::ErrState));
    else copyStr(hState, sizeof(hState), v);
  }
  copyStr(sUrl, sizeof(sUrl), school_url);
  if (!o["school_url"].isUnbound()) {
    const char* v = o["school_url"] | "";
    if (!o["school_url"].is<const char*>()) fail("school_url", tr(S::ErrLink));
    else if (!v[0]) sUrl[0] = '\0';  // empty: our own feed for the state
    else if (!validateIcsUrl(v, sUrl, sizeof(sUrl))) fail("school_url", tr(S::ErrLink));
  }
  char icsNames[ICS_MAX_FEEDS][CFG_ICS_NAME_MAX];
  uint8_t icsEvery[ICS_MAX_FEEDS];
  for (int i = 0; i < ICS_MAX_FEEDS; i++) {
    copyStr(icsNames[i], sizeof(icsNames[i]), ics_names[i]);
    icsEvery[i] = ics_every[i];
  }
  static const char* const ICS_NAME_FIELDS[ICS_MAX_FEEDS] = {"ics_names.0", "ics_names.1", "ics_names.2"};
  names("ics_names", ICS_NAME_FIELDS, S::LabelCalName, icsNames);
  static const char* const ICS_EVERY_FIELDS[ICS_MAX_FEEDS] = {"ics_every.0", "ics_every.1", "ics_every.2"};
  if (o["ics_every"].is<JsonArrayConst>()) {
    JsonArrayConst arr = o["ics_every"].as<JsonArrayConst>();
    for (int i = 0; i < ICS_MAX_FEEDS && i < (int)arr.size(); i++) {
      const int v = arr[i] | -1;
      if (v >= icslinks::EVERY_CALENDAR && v <= icslinks::EVERY_MORNING) icsEvery[i] = (uint8_t)v;
      else fail(ICS_EVERY_FIELDS[i], tr(S::ErrIcsEvery));
    }
  }
  uint8_t monthMask = ics_month_mask;
  if (o["ics_month"].is<JsonArrayConst>()) {
    monthMask = 0;
    int i = 0;
    for (JsonVariantConst v : o["ics_month"].as<JsonArrayConst>()) {
      if (i < ICS_MAX_FEEDS && v.is<bool>() && v.as<bool>()) monthMask |= (uint8_t)(1 << i);
      i++;
    }
  }

  copyStr(mqttIp, sizeof(mqttIp), mqtt_ip);
  if (!o["mqtt_ip"].isUnbound()) {
    const char* ip = o["mqtt_ip"] | "";
    if (!fits(ip, sizeof(mqttIp)) || !validatePrinterAddress(ip))
      fail("mqtt_ip", tr(S::ErrPrinterAddress));
    else copyStr(mqttIp, sizeof(mqttIp), ip);
  }
  if (!o["mqtt_port"].isUnbound()) {
    long p = o["mqtt_port"].is<const char*>() ? parseMqttPort(o["mqtt_port"].as<const char*>()) : (long)(o["mqtt_port"] | -1);
    if (p < 1 || p > 65535) {
      if (mqttIp[0]) fail("mqtt_port", tr(S::ErrPort));
      else p = 8883;
    }
    if (p >= 1 && p <= 65535) port = (int)p;
  }

  struct SecretField {
    const char* key;
    char* target;
    size_t cap;
  };
  SecretField secrets[] = {{"wifi_pass", wifi_pass, sizeof(wifi_pass)},
                           {"mqtt_pass", mqtt_pass, sizeof(mqtt_pass)},
                           {"pkge_key", pkge_api_key, sizeof(pkge_api_key)},
                           {"adb_key", aerodatabox_key, sizeof(aerodatabox_key)}};
  for (const SecretField& f : secrets) {
    SecretOp op = secretOp(o[f.key]);
    if (op == SecretOp::Bad || (op == SecretOp::Set && !fits(o[f.key].as<const char*>(), f.cap)))
      fail(f.key, tr(S::ErrSecret));
  }

  PinPreset preset = activePinPreset;
  PinConfig pins = customPins;
  if (!o["pin_preset"].isUnbound()) {
    const char* key = o["pin_preset"] | "";
    preset = parsePinPreset(key, DEFAULT_PIN_PRESET);
    if (strcmp(pinPresetValue(preset), key) != 0) fail("pin_preset", tr(S::ErrPinPreset));
  }
  if (o["pins"].is<JsonObjectConst>()) {
    JsonObjectConst p = o["pins"];
    auto pin = [&](const char* k, int16_t cur) -> int16_t {
      if (p[k].isUnbound()) return cur;
      if (p[k].isNull()) return PIN_UNASSIGNED;
      int v = p[k] | -1;
      return v < 0 || v > 48 ? PIN_UNASSIGNED : (int16_t)v;
    };
    pins.epdCs = pin("epd_cs", pins.epdCs);
    pins.epdDc = pin("epd_dc", pins.epdDc);
    pins.epdRst = pin("epd_rst", pins.epdRst);
    pins.epdBusy = pin("epd_busy", pins.epdBusy);
    pins.epdSck = pin("epd_sck", pins.epdSck);
    pins.epdMosi = pin("epd_mosi", pins.epdMosi);
    pins.displayPower = pin("display_power", pins.displayPower);
    pins.battery = pin("battery", pins.battery);
    pins.demoButton = pin("demo_button", pins.demoButton);
  }
  if (preset == PinPreset::Custom && !hasRequiredDisplayPins(pins))
    fail("pins", tr(S::ErrPins));

  i18n::Lang lang = ui_lang;
  if (!o["lang"].isUnbound()) {
    const char* code = o["lang"] | "";
    lang = i18n::parseLang(code);
    if (strcmp(code, i18n::langCode(lang)) != 0) fail("lang", tr(S::ErrLang));
  }

  if (errors.size()) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = tr(S::ErrNothingSaved);
    out["errors"] = errors;
    sendJson(400, out);
    return;
  }

  // 2. Apply. The switches: a bool sets it, anything else keeps it (the keys are the app's names).
  const struct {
    const char* key;
    bool* target;
  } SWITCHES[] = {{"sleep_on", &sleep_on},           {"picture_on", &picture_on}, {"holidays_on", &holidays_on},
                  {"school_on", &school_on},         {"cal_birthdays", &cal_birthdays}, {"ota_auto", &otaAutoInstall},
                  {"ota_beta", &otaBeta},            {"clock_24h", &clock_24h}, {"quiet_enabled", &quiet_on}};
  for (const auto& sw : SWITCHES)
    if (o[sw.key].is<bool>()) *sw.target = o[sw.key];
  copyStr(device_name, sizeof(device_name), name);
  if (ssid[0]) copyStr(wifi_ssid, sizeof(wifi_ssid), ssid);
  copyStr(weather_location, sizeof(weather_location), loc);
  copyStr(mqtt_sn, sizeof(mqtt_sn), mqttSn);
  copyStr(printer_name, sizeof(printer_name), pname);
  copyStr(printer_merge, sizeof(printer_merge), pmerge);
  copyStr(screen_windows, sizeof(screen_windows), scrWindows);
  for (int i = 0; i < 3; i++) copyStr(screen_layout[i], sizeof(screen_layout[i]), scrLayouts[i]);
  screen_count = scrCount;
  for (int i = 0; i < 4; i++) copyStr(screen_names[i], sizeof(screen_names[i]), scrNames[i]);
  if (o["printer_idle"].is<int>() && (o["printer_idle"].as<int>() == 0 || o["printer_idle"].as<int>() == 1))
    printer_idle = (uint8_t)o["printer_idle"].as<int>();
  copyStr(makerworld_uid, sizeof(makerworld_uid), mw);
  copyStr(device_timezone, sizeof(device_timezone), tz);
  copyStr(stock_symbols, sizeof(stock_symbols), stocks);
  for (int i = 0; i < ICS_MAX_FEEDS; i++) copyStr(ics_urls[i], sizeof(ics_urls[i]), ics[i]);
  copyStr(bday_url, sizeof(bday_url), bday);
  copyStr(waste_url, sizeof(waste_url), wasteLink);
  copyStr(holiday_state, sizeof(holiday_state), hState);
  copyStr(school_url, sizeof(school_url), sUrl);
  ics_month_mask = monthMask;
  for (int i = 0; i < ICS_MAX_FEEDS; i++) {
    copyStr(ics_names[i], sizeof(ics_names[i]), icsNames[i]);
    ics_every[i] = icsEvery[i];
  }
  copyStr(mqtt_ip, sizeof(mqtt_ip), mqttIp);
  mqtt_port = port;
  for (const SecretField& f : secrets) {
    SecretOp op = secretOp(o[f.key]);
    if (op == SecretOp::Clear) f.target[0] = '\0';
    else if (op == SecretOp::Set && o[f.key].as<const char*>()[0]) copyStr(f.target, f.cap, o[f.key].as<const char*>());
  }
  // Stage 9: a complete Wi-Fi (name and password) ends the gift mode.
  gift_pending = gift::stillPending(gift_pending, wifi_ssid[0] != '\0' && wifi_pass[0] != '\0');
  clock_interval = (uint8_t)clockInt;
  for (int i = 0; i < 4; i++) data_interval[i] = intervals[i];
  quiet_from = (uint16_t)qFrom;
  quiet_to = (uint16_t)qTo;
  battery_mah = (uint16_t)batMah;
  ui_lang = lang;
  activePinPreset = preset;
  customPins = pins;
  applyStoredPinSelection();
  configSave();

  // Back into the same mode, so the app reconnects and editing goes on ("Done" ends it). The
  // first start (no Wi-Fi saved before) ends with the dashboard; "finish" / "stay" decide it.
  bool stay = in["stay"].is<bool>() ? in["stay"].as<bool>() : !(in["finish"] | firstRun);
  JsonDocument out;
  out["ok"] = true;
  out["restart"] = true;
  out["stay"] = stay;
  sendJson(200, out);
  if (stay) setupScheduleRestartSameMode(3000);  // 3 s: time for the app to send the layout too
  else setupScheduleRestart(3000);
}

// ---------- layout ----------
// Reads a layout request into template key + box string + show mask. False (answer sent) if bad.
bool parseLayoutRequest(const JsonDocument& in, char* tpl, size_t tplCap, char* boxes, size_t boxCap, uint16_t& mask) {
  const char* key = in["template"] | "";
  mask = widget_show_mask;
  boxes[0] = '\0';
  if (!strcmp(key, "custom")) {
    layouts::BoxLayout l;
    l.statusBar = in["statusBar"] | true;
    JsonArrayConst arr = in["boxes"].as<JsonArrayConst>();
    if (arr.size() > (size_t)layouts::MAX_BOXES) {
      sendError(400, boxErrorText(layouts::BoxError::TooMany));
      return false;
    }
    for (JsonObjectConst b : arr) {
      int widget = -1;
      if (!b["widget"].isNull()) {
        const char* wk = b["widget"] | "";
        widget = layouts::widgetFromKey(wk, strlen(wk));
        if (widget < 0) {
          sendError(400, boxErrorText(layouts::BoxError::UnknownWidget));
          return false;
        }
      }
      int c = b["c"] | -1, r = b["r"] | -1, w = b["w"] | 0, h = b["h"] | 0;
      if (c < 0 || r < 0 || c > 9 || r > 9 || w < 1 || h < 1 || w > 9 || h > 9) {
        sendError(400, boxErrorText(layouts::BoxError::Outside));
        return false;
      }
      l.boxes[l.count++] = layouts::Box{(uint8_t)c, (uint8_t)r, (uint8_t)w, (uint8_t)h, (int8_t)widget};
    }
    layouts::BoxError e = layouts::validateBoxes(l);
    if (e != layouts::BoxError::None) {
      sendError(400, boxErrorText(e));
      return false;
    }
    if (!layouts::writeBoxes(l, boxes, boxCap)) {
      sendError(400, tr(S::ApiLayoutTooLong));
      return false;
    }
    copyStr(tpl, tplCap, "custom");
    return true;
  }
  if (layouts::templateIndex(key) < 0) {
    sendError(400, tr(S::ApiUnknownLayout));
    return false;
  }
  copyStr(tpl, tplCap, key);
  if (in["show"].is<JsonArrayConst>()) {
    mask = alwaysShown();
    for (JsonVariantConst v : in["show"].as<JsonArrayConst>()) {
      const char* wk = v | "";
      int id = layouts::widgetFromKey(wk, strlen(wk));
      if (id > 0) mask |= layouts::widgetBit(static_cast<WidgetId>(id));
    }
  }
  return true;
}

void handleLayout() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  char tpl[CFG_LAYOUT_MAX], boxes[CFG_LAYOUT_BOXES_MAX];
  uint16_t mask;
  if (!parseLayoutRequest(in, tpl, sizeof(tpl), boxes, sizeof(boxes), mask)) return;
  copyStr(layout_template, sizeof(layout_template), tpl);
  if (boxes[0]) copyStr(layout_boxes, sizeof(layout_boxes), boxes);
  widget_show_mask = mask;
  configSave();
  sendOk();
  setupScheduleDashboard();
}

// 1-bit BMP of the layout in the request, drawn by the device (same code as the screen).
void handlePreview() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  char tpl[CFG_LAYOUT_MAX], boxes[CFG_LAYOUT_BOXES_MAX];
  uint16_t mask = widget_show_mask;
  const bool privacy = !strcmp(in["template"] | "", "privacy");
  const bool privacyPicture = privacy && (in["picture"] | picture_on);
  if (privacy) {  // build 90: the privacy screen of screens 2-4 (part D: with the picture's place)
    copyStr(tpl, sizeof(tpl), "custom");
    copyStr(boxes, sizeof(boxes), privacyPicture ? PRIVACY_PICTURE_BOXES : PRIVACY_BOXES);
  } else if (!parseLayoutRequest(in, tpl, sizeof(tpl), boxes, sizeof(boxes), mask)) {
    return;
  }

  GFXcanvas1* img = new (std::nothrow) GFXcanvas1(800, 480);
  if (!img || !img->getBuffer()) {
    delete img;
    sendError(503, tr(S::ApiPreviewMemory));
    return;
  }
  // The app's current (maybe unsaved) 12 / 24-hour choice, only for this picture.
  const bool saved24h = clock_24h;
  if (in["clock_24h"].is<bool>()) clock_24h = in["clock_24h"];
  setCanvas(img);
  img->fillScreen(GxEPD_WHITE);
  loadLayoutFrom(tpl, boxes, mask);
  if (privacyPicture) drawSparseStringCentered(&Heading_22, 400, 220, tr(S::PicturePreview), GxEPD_BLACK);
  FullScreenParts parts;
  parts.printer = parts.weather = parts.agenda = parts.stocks = parts.month = parts.tracking = true;
  drawFullScreen(parts);
  setCanvas(nullptr);
  clock_24h = saved24h;
  loadLayout();  // back to the saved layout

  // BMP: 14 + 40 byte headers, 2-color palette (0 = black, 1 = white), rows bottom-up, 100 bytes each.
  const uint32_t rowBytes = 100, imageBytes = rowBytes * 480, offset = 14 + 40 + 8;
  uint8_t head[62] = {};
  auto put32 = [&](int at, uint32_t v) {
    for (int i = 0; i < 4; i++) head[at + i] = (v >> (8 * i)) & 0xFF;
  };
  head[0] = 'B';
  head[1] = 'M';
  put32(2, offset + imageBytes);
  put32(10, offset);
  put32(14, 40);
  put32(18, 800);
  put32(22, 480);
  head[26] = 1;   // planes
  head[28] = 1;   // bits per pixel
  put32(34, imageBytes);
  put32(46, 2);   // colors used
  // palette: black, white (B, G, R, 0)
  head[58] = head[59] = head[60] = 0xFF;
  srv->setContentLength(offset + imageBytes);
  srv->sendHeader("Cache-Control", "no-store");
  srv->send(200, "image/bmp", "");
  srv->sendContent((const char*)head, sizeof(head));
  const uint8_t* buf = img->getBuffer();  // canvas bit 1 = white, MSB first, 100 bytes per row
  uint8_t chunk[rowBytes * 8];  // on the stack: 800 bytes
  for (int y = 479; y >= 0;) {
    size_t n = 0;
    for (int k = 0; k < 8 && y >= 0; k++, y--) {
      memcpy(chunk + n, buf + y * rowBytes, rowBytes);
      n += rowBytes;
    }
    srv->sendContent((const char*)chunk, n);
  }
  delete img;
}

// ---------- network ----------
void handleNetworks() {
  if (!allow()) return;
  int n = WiFi.scanNetworks();
  JsonDocument doc;
  JsonArray arr = doc["networks"].to<JsonArray>();
  // strongest first, each name once
  for (int pass = 0; pass < n && arr.size() < 30; pass++) {
    int best = -1;
    for (int i = 0; i < n; i++) {
      if (WiFi.SSID(i).length() == 0) continue;
      bool listed = false;
      for (JsonObject o : arr)
        if (WiFi.SSID(i) == (const char*)o["ssid"]) listed = true;
      if (listed) continue;
      if (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)) best = i;
    }
    if (best < 0) break;
    JsonObject o = arr.add<JsonObject>();
    o["ssid"] = WiFi.SSID(best);
    o["rssi"] = WiFi.RSSI(best);
    o["secure"] = WiFi.encryptionType(best) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  sendJson(200, doc);
}

void handleWifiTest() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  const char* ssid = in["ssid"] | "";
  // No "pass": the saved password (same network); "" = an open network.
  const char* pass = in["pass"].is<const char*>() ? in["pass"].as<const char*>() : nullptr;
  if (!ssid[0]) {
    sendError(400, tr(S::ApiChooseNetwork));
    return;
  }
  if (setupKind == SetupKind::Home) {
    // The device is connected with the saved network right now; reconnecting would cut off this
    // very request (and a wrong password would leave edit mode unreachable).
    JsonDocument out;
    if (strcmp(ssid, wifi_ssid) != 0) {
      sendError(400, tr(S::ApiOtherNetwork));
      return;
    }
    out["ok"] = !pass || strcmp(pass, wifi_pass) == 0;
    if (!(out["ok"] | false)) out["error"] = tr(S::ApiNotSavedPass);
    sendJson(200, out);
    return;
  }
  char err[80] = "";
  bool ok = setupStaConnect(ssid, pass, err, sizeof(err));
  JsonDocument out;
  out["ok"] = ok;
  if (!ok) out["error"] = err;
  sendJson(200, out);
}

void handleCheckCalendar() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  char url[CFG_ICS_URL_MAX];
  const bool wasteLink = in["waste"] | false;  // stage 10: the pickup calendar (typed or saved)
  if (in["index"].is<int>()) {
    int i = in["index"];
    if (i < 0 || i >= ICS_MAX_FEEDS || !ics_urls[i][0]) {
      sendError(400, tr(S::ApiNoSavedLink));
      return;
    }
    copyStr(url, sizeof(url), ics_urls[i]);
  } else if (in["bday"] | false) {
    if (!bday_url[0]) {
      sendError(400, tr(S::ApiNoSavedLink));
      return;
    }
    copyStr(url, sizeof(url), bday_url);
  } else if (wasteLink && !in["url"].is<const char*>()) {  // stage 10: the saved pickup calendar
    if (!waste_url[0]) {
      sendError(400, tr(S::ApiNoSavedLink));
      return;
    }
    copyStr(url, sizeof(url), waste_url);
  } else if (!validateIcsUrl(in["url"] | "", url, sizeof(url)) || !url[0]) {
    sendError(400, tr(S::ErrLink));
    return;
  }
  if (!setupEnsureOnline()) {
    sendOffline();
    return;
  }
  // Stage 10: the waste link's abfall.io period moved to today, as the waste box reads it. Static: the
  // check runs a TLS download on the web server's 8 KB stack (one request at a time).
  static char checked[CFG_ICS_URL_MAX];
  const personal::Date today = localToday();
  if (wasteLink && today.valid()) waste::withPeriod(url, today.y, today.m, today.d, checked, sizeof(checked));
  else copyStr(checked, sizeof(checked), url);
  char err[96] = "";
  int events = checkIcsLink(checked, err, sizeof(err));
  JsonDocument out;
  out["ok"] = events >= 0;
  if (events >= 0) out["events"] = events;
  else out["error"] = err;
  sendJson(200, out);
}

void handlePlaces() {
  if (!allow()) return;
  String q = srv->arg("q");
  q.trim();
  if (q.length() < 2) {
    JsonDocument out;
    out["places"].to<JsonArray>();
    sendJson(200, out);
    return;
  }
  if (!setupEnsureOnline()) {
    sendOffline();
    return;
  }
  PlaceResult found[5];
  int n = searchPlaces(q.c_str(), found, 5);
  if (n < 0) {
    sendError(502, tr(S::ApiPlacesNoAnswer));
    return;
  }
  JsonDocument out;
  JsonArray arr = out["places"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = found[i].name;
    o["detail"] = found[i].detail;
  }
  sendJson(200, out);
}

// ---------- personal data (stage 4) ----------
void sendFile(const char* path, const char* emptyJson) {
  constexpr size_t CAP = 16 * 1024;
  std::unique_ptr<char[]> buf(new (std::nothrow) char[CAP]);  // heap: little static RAM
  size_t n = buf ? readUserFile(path, buf.get(), CAP) : 0;
  srv->sendHeader("Cache-Control", "no-store");
  srv->send(200, "application/json", n ? buf.get() : emptyJson);
}

void handleGetTasks() {
  if (allow()) sendFile(USER_TASKS_FILE, "{\"tasks\":[]}");
}
void handleGetCountdowns() {  // stage 10
  if (allow()) sendFile(USER_COUNTDOWN_FILE, "{\"countdowns\":[]}");
}
void handlePutCountdowns() {
  if (!allow()) return;
  String bodyStr;
  if (!readBody(bodyStr)) return;
  personal::CountdownList list;  // three short entries: small enough for the stack
  char err[96];
  if (!personal::parseCountdowns(bodyStr.c_str(), bodyStr.length(), list, err, sizeof(err), screenFontHas, ui_lang))
    return sendError(400, err);
  if (!saveUserCountdowns(list)) return sendError(500, tr(S::ApiCountdownsNotSaved));
  sendOk();
  setupScheduleDashboard();
}
void handleGetNote() {
  if (allow()) sendFile(USER_NOTE_FILE, "{\"note\":\"\"}");
}

void handlePutTasks() {
  if (!allow()) return;
  String bodyStr;
  if (!readBody(bodyStr)) return;
  const char* body = bodyStr.c_str();
  size_t len = bodyStr.length();
  std::unique_ptr<personal::TaskList> listP(new (std::nothrow) personal::TaskList());
  if (!listP) {
    sendError(503, tr(S::ApiNoMemory));
    return;
  }
  personal::TaskList& list = *listP;
  char err[96], removed[32];
  if (!personal::parseTasks(body, len, list, err, sizeof(err), screenFontHas, removed, sizeof(removed), ui_lang)) {
    sendError(400, err);
    return;
  }
  // Done tasks keep the date they were ticked off (new ones: today) and go after 30 days.
  personal::Date today = localToday();
  personal::stampDoneDates(list, userTasks(), today);
  personal::purgeDoneTasks(list, today);
  if (!saveUserTasks(list)) {
    sendError(500, tr(S::ApiTasksNotSaved));
    return;
  }
  sendOk(removed);
  setupScheduleDashboard();
}

void handlePutNote() {
  if (!allow()) return;
  String bodyStr;
  if (!readBody(bodyStr)) return;
  const char* body = bodyStr.c_str();
  size_t len = bodyStr.length();
  std::unique_ptr<char[]> noteP(new (std::nothrow) char[personal::NOTE_BYTES]);
  if (!noteP) {
    sendError(503, tr(S::ApiNoMemory));
    return;
  }
  char* note = noteP.get();
  char err[96], removed[32];
  if (!personal::parseNote(body, len, note, personal::NOTE_BYTES, err, sizeof(err), screenFontHas, removed,
                           sizeof(removed), ui_lang)) {
    sendError(400, err);
    return;
  }
  if (!saveUserNote(note)) {
    sendError(500, tr(S::ApiNoteNotSaved));
    return;
  }
  sendOk(removed);
  setupScheduleDashboard();
}

void handleGetBirthdays() {
  if (!allow()) return;
  JsonDocument doc;
  const personal::BirthdayList& manual = userBirthdays();
  JsonArray m = doc["manual"].to<JsonArray>();
  for (int i = 0; i < manual.count; i++) {
    JsonObject o = m.add<JsonObject>();
    o["name"] = manual.items[i].name;
    o["day"] = manual.items[i].day;
    o["month"] = manual.items[i].month;
    o["year"] = manual.items[i].year;
  }
  std::unique_ptr<personal::Upcoming[]> up(new (std::nothrow) personal::Upcoming[personal::MAX_BIRTHDAYS]);
  int n = up ? personal::upcomingBirthdays(manual, userFeedBirthdays(), localToday(), up.get(), personal::MAX_BIRTHDAYS,
                                                personal::BDAY_HORIZON_DAYS, &userCalBirthdays()) : 0;
  JsonArray u = doc["upcoming"].to<JsonArray>();
  for (int i = 0; i < n; i++) {
    JsonObject o = u.add<JsonObject>();
    char date[11];
    personal::formatIsoDate(up[i].date, date, sizeof(date));
    o["name"] = up[i].who->name;
    o["date"] = date;
    o["days"] = up[i].days;
    o["age"] = up[i].age;
    o["fromFeed"] = up[i].fromFeed;
  }
  sendJson(200, doc);
}

void handlePutBirthdays() {
  if (!allow()) return;
  String bodyStr;
  if (!readBody(bodyStr)) return;
  const char* body = bodyStr.c_str();
  size_t len = bodyStr.length();
  std::unique_ptr<personal::BirthdayList> listP(new (std::nothrow) personal::BirthdayList());
  if (!listP) {
    sendError(503, tr(S::ApiNoMemory));
    return;
  }
  personal::BirthdayList& list = *listP;
  char err[96], removed[32];
  if (!personal::parseBirthdays(body, len, "manual", list, err, sizeof(err), screenFontHas, removed, sizeof(removed),
                                ui_lang)) {
    sendError(400, err);
    return;
  }
  if (!saveUserBirthdays(list)) {
    sendError(500, tr(S::ApiBdaysNotSaved));
    return;
  }
  sendOk(removed);
  setupScheduleDashboard();
}

// ---------- diagnostics (build 72, docs/plans/STAGE5B_DIAGNOSTICS.md) ----------
constexpr size_t LOG_READ_MAX = 24 * 1024;

void handleDiagnostics() {
  if (!allow()) return;
  JsonDocument doc;
  time_t now = time(nullptr);
  doc["time"] = appTime(now);
  doc["version"] = FW_VERSION;
  doc["bootCount"] = bootCount;

  // Build 99: the log itself comes from /api/log.txt (the app reads it next): copying its 200 lines
  // into this answer made it about 30 KB and slow.

  // Battery now and the hourly history ("unix,millivolts,usb").
  JsonObject bat = doc["battery"].to<JsonObject>();
  bat["sensor"] = hasBatteryPin();
  if (hasBatteryPin()) {
    float v = readBattery();
    bat["mv"] = (int)(v * 1000.0f + 0.5f);
    bat["plausible"] = batteryReadingPlausible(v);
    bat["percent"] = batteryPercentNow();
    float qv;
    time_t qat;
    if (batteryQuiet(qv, qat, 3 * 3600)) {  // last reading with Wi-Fi off (now it sags under the radio)
      bat["quietMv"] = (int)(qv * 1000.0f + 0.5f);
      bat["quietAt"] = (long)qat;
      bat["quietPercent"] = batteryReadingPlausible(qv) ? batteryPercent(qv) : -1;
    }
  }
  bat["usb"] = usbPowered();
  bat["minMv"] = (int)(BATTERY_MIN_RUNNING_V * 1000);
  {  // stage 8 (C5): the use measured from the hourly readings
    const battrate::Rate r = batteryMeasuredRate();
    JsonObject m = bat["measured"].to<JsonObject>();
    m["valid"] = r.valid;
    if (r.valid) {
      m["pctPerDay"] = (int)(r.pctPerDay * 10 + 0.5) / 10.0;
      m["days"] = (int)(100.0f / r.pctPerDay + 0.5f);
      m["hours"] = (int)(r.hours + 0.5f);
      m["interval"] = r.interval;
    }
  }
  JsonArray hist = bat["history"].to<JsonArray>();
  {
    std::unique_ptr<char[]> csv(new (std::nothrow) char[8 * 1024]);
    size_t len = csv ? readUserFile("/battery.csv", csv.get(), 8 * 1024) : 0;
    for (char* line = csv.get(); len && line && *line;) {
      char* next = strchr(line, '\n');
      if (next) *next = '\0';
      long t = 0;
      int mv = 0, usb = 0;
      if (sscanf(line, "%ld,%d,%d", &t, &mv, &usb) == 3) {
        JsonArray p = hist.add<JsonArray>();
        p.add(t);
        p.add(mv);
        p.add(usb);
      }
      line = next ? next + 1 : nullptr;
    }
  }

  // Services: last success, failures, next retry, old data.
  struct Svc {
    Service s;
    const char* key;
    S name;
  };
  const Svc svcs[] = {{Service::Weather, "weather", S::ProbWeather},
                      {Service::Stocks, "stocks", S::ProbStocks},
                      {Service::Calendar, "calendar", S::ProbCalendar},
                      {Service::Tracking, "tracking", S::SvcParcels}};
  JsonArray services = doc["services"].to<JsonArray>();
  for (const Svc& v : svcs) {
    const ServiceState& st = serviceStates[(int)v.s];
    JsonObject o = services.add<JsonObject>();
    o["key"] = v.key;
    o["name"] = tr(v.name);
    o["lastOk"] = (long)st.lastOk;
    o["failures"] = st.failures;
    o["retryAt"] = st.failures ? (long)st.retryAt : 0;
    // Stage 10: the data type's own interval, as the screen's "old" badge (Dashboard.cpp drawStaleMark).
    o["stale"] = isStale(st, now, (time_t)data_interval[(int)v.s] * 60);
  }
  JsonArray probs = doc["problems"].to<JsonArray>();
  for (const ProblemText& p : PROBLEM_TEXTS)
    if (problems & p.flag) probs.add(p.key);
  JsonObject wifi = doc["wifi"].to<JsonObject>();
  wifi["failures"] = wifiFailures;
  wifi["retryAfter"] = wifiFailures ? (long)wifiRetryAfter : 0;
  wifi["rssi"] = setupOnline() ? WiFi.RSSI() : 0;
  doc["lastTimeSync"] = (long)lastNtpSync;
  JsonObject heap = doc["heap"].to<JsonObject>();
  heap["free"] = ESP.getFreeHeap();
  heap["minFree"] = ESP.getMinFreeHeap();
  heap["largest"] = ESP.getMaxAllocHeap();
  sendJson(200, doc);
}

void handleLogText() {
  if (!allow()) return;
  std::unique_ptr<char[]> text(new (std::nothrow) char[LOG_READ_MAX]);
  if (!text) {
    sendError(503, tr(S::ApiNoMemory));
    return;
  }
  size_t len = logReadAll(text.get(), LOG_READ_MAX);
  srv->sendHeader("Cache-Control", "no-store");
  srv->sendHeader("Content-Disposition", "attachment; filename=\"dashboard-log.txt\"");
  srv->send_P(200, "text/plain; charset=utf-8", text.get(), len);  // send_P: content with a length
}

void handleLogClear() {
  if (!allow() || !jsonType()) return;
  logClear();
  sendOk();
}

// ---------- device ----------
void handleLogin() {
  if (!allow(false)) return;
  if (setupKind != SetupKind::Home) {
    sendOk();
    return;
  }
  JsonDocument in;
  if (!readJson(in)) return;
  String cookie;
  if (!setupLogin(in["code"] | "", cookie)) {
    sendError(400, tr(S::ApiWrongCode));
    return;
  }
  setupNoteActivity();
  srv->sendHeader("Set-Cookie", cookie);
  sendOk();
}

void handleUpdate() {
  if (!allow() || !jsonType()) return;
  if (!wifi_ssid[0]) {
    sendError(400, tr(S::ApiSaveWifiFirst));
    return;
  }
  updateRequest = UPDATE_REQUEST_MAGIC;
  sendOk();
  setupScheduleRestart(1500);
}

// ---------- profiles (stage 9 part A) ----------
// The list for the app: built-in and own profiles, the active one, whether its look changed since.
void sendProfiles(const profiles::OwnList& own, bool full = false) {
  JsonDocument doc;
  doc["ok"] = true;
  doc["active"] = profile_active;
  doc["changed"] = profileChanged();
  doc["max"] = profiles::MAX_OWN;
  JsonArray builtin = doc["builtin"].to<JsonArray>();
  for (const profiles::Builtin& b : profiles::BUILTINS) {
    JsonObject o = builtin.add<JsonObject>();
    o["id"] = b.id;
    o["name"] = tr(b.name);
  }
  JsonArray mine = doc["own"].to<JsonArray>();
  for (int i = 0; i < own.count; i++) {
    JsonObject o = mine.add<JsonObject>();
    o["id"] = profiles::ownId(i);
    o["name"] = own.p[i].name;
    if (full) profiles::writeLook(o["look"].to<JsonObject>(), own.p[i].look);  // stage 10: the export
  }
  // On the heap (not a 1 KB copy on the stack) and alive until the answer is out: the JSON may point into it.
  std::unique_ptr<profiles::Look> now(full ? new (std::nothrow) profiles::Look() : nullptr);
  if (now) {
    currentLook(*now);
    profiles::writeLook(doc["look"].to<JsonObject>(), *now);
  }
  sendJson(200, doc);
}

void sendProfileError(const char* field, S text) {
  JsonDocument out;
  out["ok"] = false;
  out["error"] = tr(text);
  out["errors"][field] = tr(text);
  sendJson(400, out);
}

void handleGetProfiles() {
  if (!allow()) return;
  std::unique_ptr<profiles::OwnList> own(new (std::nothrow) profiles::OwnList());
  if (!own) return sendError(500, tr(S::ErrProfileFile));
  loadOwnProfiles(*own);
  sendProfiles(*own, srv->hasArg("full"));
}

// The profile actions, each its own function (build 100): one function for all of them reserved 6.3 KB of
// stack for every call, which with the file reading overflowed the web server's 8 KB loop task (the
// watchdog reset the board on every profile tap). tools/dev/stack_frames.py checks the frames per build.
__attribute__((noinline)) void profileApply(const profiles::OwnList& own, int id) {
  const int idx = profiles::ownIndex(id);
  const profiles::Builtin* b = profiles::builtinById(id);
  const profiles::Look* look = b ? &b->look : idx >= 0 && idx < own.count ? &own.p[idx].look : nullptr;
  if (!look) return sendProfileError("id", S::ErrProfileUnknown);
  crashtrail::step("profile apply %d: settings", id);
  applyLook(*look);
  profile_active = (uint8_t)id;
  profile_sig = profiles::lookHash(*look);
  configSave();
  logPrintf("[Profiles] applied %d; heap %u free, %u largest block\n", id, (unsigned)ESP.getFreeHeap(),
            (unsigned)ESP.getMaxAllocHeap());
  setupScheduleDashboard();  // the screen shows the new look right away; the app stays connected
  crashtrail::step("profile apply %d: answer", id);
  sendProfiles(own);
}

// Stage 10: the own profiles and the look of an exported file; the list is replaced as a whole.
__attribute__((noinline)) void profileImport(const JsonDocument& in, profiles::OwnList& fresh) {
  profiles::clearList(fresh);
  for (JsonObjectConst o : in["own"].as<JsonArrayConst>()) {
    if (fresh.count >= profiles::MAX_OWN) break;
    profiles::Own& p = fresh.p[fresh.count++];
    profiles::copyText(p.name, sizeof(p.name), o["name"]);
    profiles::readLook(o["look"], p.look);
    if (!profiles::validName(p.name, screenFontHas) || !profiles::validLook(p.look))
      return sendProfileError("own", S::ErrImportLook);
  }
  std::unique_ptr<profiles::Look> look(new (std::nothrow) profiles::Look());
  if (!look) return sendError(503, tr(S::ApiNoMemory));
  profiles::readLook(in["look"], *look);
  if (!profiles::validLook(*look)) return sendProfileError("look", S::ErrImportLook);
  if (!saveOwnProfiles(fresh)) return sendError(500, tr(S::ErrProfileFile));
  applyLook(*look);
  profile_active = 0;  // the imported look stands on its own
  configSave();
  setupScheduleDashboard();
  sendProfiles(fresh);
}

// add / save / rename / delete: the list changes, is stored, and the active profile with it.
__attribute__((noinline)) void profileEdit(const char* action, int id, const char* name, profiles::OwnList& own) {
  const int idx = profiles::ownIndex(id);
  const bool ownValid = idx >= 0 && idx < own.count;
  if (!strcmp(action, "add")) {
    if (own.count >= profiles::MAX_OWN) return sendProfileError("profiles", S::ErrProfilesFull);
    if (!profiles::validName(name, screenFontHas)) return sendProfileError("name", S::ErrProfileName);
    profiles::Own& p = own.p[own.count++];
    snprintf(p.name, sizeof(p.name), "%s", name);
    currentLook(p.look);
    profile_active = (uint8_t)profiles::ownId(own.count - 1);
    profile_sig = profiles::lookHash(p.look);
  } else if (!ownValid) {
    return sendProfileError("id", S::ErrProfileUnknown);
  } else if (!strcmp(action, "save")) {
    currentLook(own.p[idx].look);
    profile_active = (uint8_t)id;
    profile_sig = profiles::lookHash(own.p[idx].look);
  } else if (!strcmp(action, "rename")) {
    if (!profiles::validName(name, screenFontHas)) return sendProfileError("name", S::ErrProfileName);
    snprintf(own.p[idx].name, sizeof(own.p[idx].name), "%s", name);
  } else if (!strcmp(action, "delete")) {
    for (int i = idx; i + 1 < own.count; i++) own.p[i] = own.p[i + 1];
    own.count--;
    const int activeIdx = profiles::ownIndex(profile_active);
    if (profile_active == id) profile_active = 0;
    else if (activeIdx > idx) profile_active = (uint8_t)profiles::ownId(activeIdx - 1);  // the ids move up
  } else {
    return sendProfileError("action", S::ErrProfileUnknown);
  }
  if (!saveOwnProfiles(own)) return sendError(500, tr(S::ErrProfileFile));
  configSave();  // the active profile and its hash
  sendProfiles(own);
}

// {"action": "apply" | "save" | "add" | "rename" | "delete" | "import", "id", "name"} (SETUP_API.md).
void handlePostProfiles() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  const char* action = in["action"] | "";
  std::unique_ptr<profiles::OwnList> own(new (std::nothrow) profiles::OwnList());
  if (!own) return sendError(500, tr(S::ErrProfileFile));
  // A stored list that couldn't be read (memory, or a file of a newer build) is never overwritten.
  const bool listOk = loadOwnProfiles(*own);
  if (!strcmp(action, "apply")) return profileApply(*own, in["id"] | 0);
  if (!strcmp(action, "import")) return profileImport(in, *own);
  if (!listOk) return sendError(500, tr(S::ErrProfileFile));
  profileEdit(action, in["id"] | 0, in["name"] | "", *own);
}

// Stage 9 part B, "Neu einrichten": forget the WLAN, keep everything else, show the gift screen.
void handleRegift() {
  if (!allow()) return;
  JsonDocument in;
  if (!readJson(in)) return;
  const char* greeting = in["greeting"] | "";
  if (!hasDemoButtonPin()) return sendError(400, tr(S::ErrGiftNoButton));  // nothing could wake it
  if (!gift::validGreeting(greeting, screenFontHas)) {
    JsonDocument out;
    out["ok"] = false;
    out["error"] = tr(S::ErrGreeting);
    out["errors"]["greeting"] = tr(S::ErrGreeting);
    sendJson(400, out);
    return;
  }
  copyStr(gift_msg, sizeof(gift_msg), greeting);
  gift_pending = true;
  wifi_ssid[0] = '\0';
  wifi_pass[0] = '\0';
  configSave();
  sendOk();
  esp_wifi_restore();  // the Wi-Fi driver's own copy of the network and password (as a factory reset)
  setupScheduleGift(1500);  // time for the answer to arrive
}

// Stage 9 part C: a QR code as SVG for the quick-start card: ?kind=hotspot (the setup hotspot's Wi-Fi)
// or ?kind=guide (the guide in the repository, in the screen language).
void handleQrSvg() {
  if (!allow()) return;
  const String kind = srv->arg("kind");
  char text[200];
  if (kind == "hotspot") hotspotQrText(setupHotspotSsid(), setupHotspotPassword(), text, sizeof(text));
  else if (kind == "guide")  // in the app's language (?lang=en), else the screen's
    snprintf(text, sizeof(text), "https://github.com/%s/blob/main/docs/%s", OTA_REPO,
             (srv->hasArg("lang") ? srv->arg("lang") == "en" : ui_lang == i18n::Lang::En) ? "GUIDE.md" : "ANLEITUNG.md");
  else return sendError(404, "kind: hotspot or guide");
  constexpr size_t SVG_MAX = 24 * 1024;
  std::unique_ptr<char[]> svg(new (std::nothrow) char[SVG_MAX]);
  const size_t n = svg ? qrsvg::write(text, svg.get(), SVG_MAX) : 0;
  if (!n) return sendError(503, tr(S::ApiNoMemory));
  srv->sendHeader("Cache-Control", "no-store");
  srv->send_P(200, "image/svg+xml", svg.get(), n);  // with its length: no String copy of 20 KB
}

void handleFactoryReset() {
  if (!allow() || !jsonType()) return;
  sendOk();
  delay(1500);
  configFactoryReset();  // erases everything and restarts
}

void handleFinish() {
  if (!allow() || !jsonType()) return;
  JsonDocument in;
  bool toAp = false;
  if (srv->hasArg("plain") && srv->arg("plain").length() && !deserializeJson(in, srv->arg("plain")))
    toAp = in["ap"] | false;
  if (toAp) setupRequest = SETUP_REQUEST_AP_MAGIC;  // "Change Wi-Fi": restart into the hotspot
  sendOk();
  setupScheduleRestart(1000);
}

}  // namespace

void registerApiRoutes(WebServer& server) {
  srv = &server;
  static const char* headers[] = {"Content-Type", "Cookie", "Host", "Origin"};
  server.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
  server.on("/api/state", HTTP_GET, handleState);
  server.on("/api/settings", HTTP_POST, handleSettings);
  server.on("/api/layout", HTTP_POST, handleLayout);
  server.on("/api/preview.bmp", HTTP_POST, handlePreview);
  server.on("/api/networks", HTTP_GET, handleNetworks);
  server.on("/api/wifi-test", HTTP_POST, handleWifiTest);
  server.on("/api/check-calendar", HTTP_POST, handleCheckCalendar);
  server.on("/api/places", HTTP_GET, handlePlaces);
  server.on("/api/tasks", HTTP_GET, handleGetTasks);
  server.on("/api/tasks", HTTP_PUT, handlePutTasks);
  server.on("/api/notes", HTTP_GET, handleGetNote);
  server.on("/api/notes", HTTP_PUT, handlePutNote);
  server.on("/api/birthdays", HTTP_GET, handleGetBirthdays);
  server.on("/api/birthdays", HTTP_PUT, handlePutBirthdays);
  server.on("/api/countdowns", HTTP_GET, handleGetCountdowns);
  server.on("/api/countdowns", HTTP_PUT, handlePutCountdowns);
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/update", HTTP_POST, handleUpdate);
  server.on("/api/factory-reset", HTTP_POST, handleFactoryReset);
  server.on("/api/profiles", HTTP_GET, handleGetProfiles);
  server.on("/api/regift", HTTP_POST, handleRegift);
  server.on("/api/qr.svg", HTTP_GET, handleQrSvg);
  server.on("/api/profiles", HTTP_POST, handlePostProfiles);
  server.on("/api/finish", HTTP_POST, handleFinish);
  server.on("/api/diagnostics", HTTP_GET, handleDiagnostics);
  server.on("/api/log.txt", HTTP_GET, handleLogText);
  server.on("/api/log/clear", HTTP_POST, handleLogClear);
}

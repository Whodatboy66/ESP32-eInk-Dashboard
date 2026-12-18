// Renders the dashboard on the PC into an image, with the firmware's own drawing code (src/widgets,
// src/ui) drawing on an in-memory canvas (src/ui/Canvas.h). Sample data, fixed time.
//
//   tools/render/render.sh            -> /tmp/eink-render/*.png, every case (German)
//   tools/render/render.sh out en     -> out/*.png in English
//   tools/render/render.sh out de screens -> also the setup, update and charge screens
//   tools/render/render.sh --docs     -> only the pictures the docs show, into docs/images/layouts
//
// Used to check layouts before the device and to compare a change's screens with the ones before.
#include <Adafruit_GFX.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>

#include "app.h"
#include "src/widgets/Widgets.h"
#include "src/widgets/MonthView.h"
#include "src/core/AppState.h"
#include "src/core/DataStore.h"
#include "src/services/ServiceParsers.h"
#include "src/personal/PersonalText.h"
#include "src/core/PowerPlan.h"
#include "src/core/Problems.h"
#include "src/services/Bambu.h"
#include "src/ui/Canvas.h"
#include "src/widgets/Clock.h"
#include "src/widgets/Dashboard.h"
#include "src/widgets/Registry.h"
#include "src/personal/UserStore.h"
#include "src/widgets/SleepScreen.h"
#include "src/services/Picture.h"
#include "src/widgets/StatusBar.h"
#include "src/update/UpdateScreens.h"
#include "src/web/SetupScreen.h"

// ---- What the drawing code expects from the rest of the firmware ----
HardwareSerialStub Serial;
char wifi_ssid[CFG_WIFI_SSID_MAX] = "Home";
char wifi_pass[CFG_WIFI_PASS_MAX] = "";
char mqtt_pass[CFG_MQTT_PASS_MAX] = "";
char mqtt_sn[CFG_MQTT_SN_MAX] = "";
char mqtt_ip[CFG_MQTT_IP_MAX] = "192.168.1.50";
uint16_t mqtt_port = 8883;
char device_timezone[CFG_TIMEZONE_MAX] = "CET-1CEST,M3.5.0,M10.5.0/3";
char weather_location[CFG_WEATHER_LOC_MAX] = "Berlin, DE";
char stock_symbols[CFG_STOCKS_MAX] = "AAPL,NVDA,^IXIC";
char ics_urls[ICS_MAX_FEEDS][CFG_ICS_URL_MAX] = {"https://example.org/a.ics", "", ""};
char makerworld_uid[CFG_MW_UID_MAX] = "123";
char printer_name[CFG_PRINTER_NAME_MAX] = "X1C";
char pkge_api_key[CFG_PKGE_KEY_MAX] = "key";
char aerodatabox_key[CFG_ADB_KEY_MAX] = "";
char bday_url[CFG_ICS_URL_MAX] = "";
char waste_url[CFG_ICS_URL_MAX] = "";  // set by the "waste" variants
char holiday_state[4] = "BY";
bool holidays_on = true, school_on = true;
char school_url[CFG_ICS_URL_MAX] = "";
uint8_t ics_month_mask = 1;
uint16_t data_interval[4] = {datastore::DEFAULT_INTERVALS[0], datastore::DEFAULT_INTERVALS[1],
                             datastore::DEFAULT_INTERVALS[2], datastore::DEFAULT_INTERVALS[3]};
char ics_names[ICS_MAX_FEEDS][CFG_ICS_NAME_MAX] = {"Familie", "Arbeit", ""};
uint8_t ics_every[ICS_MAX_FEEDS] = {0, 1, 0};
bool cal_birthdays = true;
school::SchoolList schoolHolidays;
int8_t lastRssi = -60;  // three Wi-Fi bars
uint8_t user_content = USER_HAS_TASKS | USER_HAS_NOTE | USER_HAS_BIRTHDAYS | USER_HAS_COUNTDOWNS;
extern int renderSample;  // tools/render/UserStoreSample.cpp
char layout_template[CFG_LAYOUT_MAX] = "classic";
char layout_boxes[CFG_LAYOUT_BOXES_MAX] = "";
char device_name[CFG_DEVICE_NAME_MAX] = "";
char powerNote[48] = "";
uint32_t powerNoteShown = 0;
uint32_t wasteNoteShown = 0;
uint16_t widget_show_mask = 0xFFFF;
bool clock_24h = true;
i18n::Lang ui_lang = i18n::Lang::De;
ServiceState serviceStates[SERVICE_COUNT];
PinConfig activePins = makePinPreset(PinPreset::Esp32C6Default);
uint16_t bootCount = 0;
bool isPrinting = false, previousIsPrinting = false, printViewOnScreen = false, bambuAuthRejected = false;
uint32_t otaAvailBuild = 0;
char otaAvailVersion[16] = "";
bool otaBeta = false;
bool renderPrinting = false;  // the variants "printing" / "printer-idle"
bool printerOff = false;      // the variant "printer-off"
char printer_merge[CFG_PRINTER_MERGE_MAX] = "";
uint8_t printer_idle = 0;
uint8_t screen_count = 1;
char screen_layout[3][CFG_LAYOUT_BOXES_MAX] = {};
char screen_windows[CFG_SCREEN_WINDOWS_MAX] = "";
bool sleep_on = false;
int8_t screenShown = 0;
char screen_names[4][CFG_SCREEN_NAME_MAX] = {};
bool picture_on = false;
bool showPrintView() { return renderPrinting; }
// The e-paper display of the screens that do their own refresh (setup, update): an 800 x 480
// bitmap here; they draw on canvas(), which is the image being written.
DashboardDisplay& getDisplay() {
  static DashboardDisplay d(DashboardPanel(0, 0, 0, 0));
  return d;
}

float readBattery() { return 3.95f; }
void batteryNoteQuiet(float) {}
float batteryForDisplay() { return 3.95f; }
void logPrint(const char* s) { fputs(s, stderr); }
void logPrint(const String& s) { fputs(s.c_str(), stderr); }
void logPrintln(const char* s) { fprintf(stderr, "%s\n", s); }
void logPrintln(const String& s) { fprintf(stderr, "%s\n", s.c_str()); }
void logPrintf(const char* fmt, ...) {
  va_list a;
  va_start(a, fmt);
  vfprintf(stderr, fmt, a);
  va_end(a);
}

// Fixed time for repeatable images: Tue 2026-11-17 09:41:20 in Germany (08:41:20 UTC).
static time_t RENDER_TIME = 1794904880;
extern "C" time_t __wrap_time(time_t* t) {
  if (t) *t = RENDER_TIME;
  return RENDER_TIME;
}


static void writePbm(const GFXcanvas1& c, const char* path) {
  FILE* f = fopen(path, "wb");
  if (!f) {
    perror(path);
    exit(1);
  }
  fprintf(f, "P4\n%d %d\n", c.width(), c.height());
  const int rowBytes = (c.width() + 7) / 8;
  for (int y = 0; y < c.height(); y++) {
    for (int b = 0; b < rowBytes; b++) {
      uint8_t out = 0;
      for (int bit = 0; bit < 8; bit++) {
        int x = b * 8 + bit;
        bool black = x < c.width() && !c.getPixel(x, y);  // canvas bit 1 = white
        if (black) out |= 0x80 >> bit;
      }
      fputc(out, f);
    }
  }
  fclose(f);
}

// ---- Sample data ----
static void sampleData() {
  // A week (the store always holds 7 days and the weather now).
  const int codes[7] = {2, 3, 61, 0, 80, 71, 2};
  const int rain[7] = {0, 35, 80, 5, 60, 40, 10};
  weather.count = 7;
  for (int i = 0; i < 7; i++) {
    WeatherDay& d = weather.day[i];
    d.temp_min = i == 1 ? -0.3f : 2 + i % 3;
    d.temp_max = 9 + i % 4;
    d.weather_code = codes[i];
    d.icon = svc::weatherIcon(d.weather_code);
    d.rainChance = rain[i];
    d.uv = 1.6f;
    d.sunrise = 7 * 60 + 59 + i;
    d.sunset = 16 * 60 + 29 - i;
  }
  weather.now = WeatherNow{true, 5.2f, 2.6f, 1.4f, 7.9f, 21.0f, 225, 79, 64, 2, svc::weatherIcon(2)};
  struct Ev { const char* title; int startH; int durH; bool allDay; };
  const Ev evs[] = {{"Dentist", 2, 1, false}, {"Team meeting", 5, 1, false},
                    {"Birthday Anna", 15, 24, true}, {"LH 400 FRA->JFK", 26, 8, false}};
  cal.eventCount = 0;
  for (const Ev& e : evs) {
    CalEventItem& it = cal.next24hEvents[cal.eventCount++];
    snprintf(it.title, sizeof(it.title), "%s", e.title);
    it.start = RENDER_TIME + e.startH * 3600;
    it.end = it.start + e.durH * 3600;
    it.allDay = e.allDay;
  }
  int days[] = {3, 9, 17, 18, 24};
  cal.daysCount = 0;
  for (int d : days) cal.daysWithEvents[cal.daysCount++] = d;
  cal.nextFlight = cal.next24hEvents[3];

  struct St { const char* n; float p, prev; };
  const St st[] = {{"MSCI World", 98.12f, 97.6f}, {"Nasdaq CC", 14.85f, 14.95f}, {"Gold (phys.)", 52.31f, 51.9f}};
  stockCount = 0;
  for (const St& s : st) {
    StockItem& it = stocks[stockCount++];
    snprintf(it.name, sizeof(it.name), "%s", s.n);
    it.price = s.p;
    it.prevClose = s.prev;
    it.dayLow = s.p * 0.98f;
    it.dayHigh = s.p * 1.01f;
  }
  trackingCount = 2;
  snprintf(tracking[0].trackNumber, sizeof(tracking[0].trackNumber), "%s", "JJD000390007712345678");
  tracking[0].status = 3;
  tracking[0].lastDate = RENDER_TIME - 7200;
  tracking[0].estDelivery = RENDER_TIME + 86400;
  snprintf(tracking[1].trackNumber, sizeof(tracking[1].trackNumber), "%s", "1Z999AA10123456784");
  tracking[1].status = 5;
  tracking[1].lastDate = RENDER_TIME - 3600;
  makerworld = MakerWorld{1240, 5230, 870, 310, 42, true};
  // Bavaria's Christmas school holidays 2026/27 (as the feed has them).
  schoolHolidays = school::SchoolList();
  schoolHolidays.count = 1;
  schoolHolidays.r[0].fromDay = personal::dayNumber(personal::Date{2026, 12, 24});
  schoolHolidays.r[0].toDay = personal::dayNumber(personal::Date{2027, 1, 8});
  snprintf(schoolHolidays.r[0].name, sizeof(schoolHolidays.r[0].name), "Weihnachtsferien");
  saveMakerWorld();  // the widget reloads its numbers from NVS
}

// The screens outside the dashboard, with sample values (the longest texts where it matters).
static bool drawScreen(const std::string& name) {
  using i18n::S;
  ota::Manifest m;
  snprintf(m.version, sizeof(m.version), "1.0");
  m.noteCount = 3;
  snprintf(m.notes[0], ota::NOTE_LEN, "German and English for the screen and the setup app");
  snprintf(m.notes[1], ota::NOTE_LEN, "Status bar: date, weather weekdays");
  snprintf(m.notes[2], ota::NOTE_LEN, "Agenda for today and tomorrow");
  char detail[112];
  if (name == "setup-ap") drawSetupScreenAp("Dashboard-Setup", "k7m2p9x4");
  else if (name == "setup-gift") drawSetupScreenAp("Dashboard-Setup", "k7m2p9x4", "Frohe Weihnachten, Oma und Opa!");
  else if (name == "gift") showGiftScreen("Frohe Weihnachten, Oma und Opa! Viel Freude damit.");
  else if (name == "gift-default") showGiftScreen("");
  else if (name == "setup-home") drawSetupScreenHome("kuechen-display.local", "192.168.178.123", "482913");
  else if (name == "update-info")
    ota::showInfo(ota::DeviceInfo{"0.9", "esp32c6_firebeetle", "2026-11-17", 82, true, "Home Network 5G", false,
                                  tr(S::UpdStable)});
  else if (name == "update-available") ota::showAvailable(m, "0.9", true, 30000);
  else if (name == "update-progress") ota::showProgress(ota::InstallStage::Downloading, 2, "1.0");
  else if (name == "update-failed") {
    snprintf(detail, sizeof(detail), tr(S::OtaNeedsNewer), "1.0", 75u);
    ota::showMessage(tr(S::OtaCheckFailed), detail);
  } else if (name == "update-battery") {
    snprintf(detail, sizeof(detail), tr(S::OtaBatteryDetail), 18, 30);
    ota::showMessage(tr(S::OtaBatteryLow), detail);
  } else if (name == "update-done") ota::showUpdated("1.0", m.notes, m.noteCount);
  else if (name == "charge") drawChargeScreen(3.42f);
  else return false;
  return true;
}

// render <out.pbm> [template] [hide] [variant] [lang]
//   template: a template key, a box string (v1;...) or screen:<name> (drawScreen)
//   hide: comma-separated widget keys switched off (Registry.cpp); lang: de (default) or en
int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : "classic.pbm";
  if (argc > 5) ui_lang = i18n::parseLang(argv[5]);
  if (argc > 2 && std::strncmp(argv[2], "screen:", 7) == 0) {
    GFXcanvas1 screen(800, 480);
    setCanvas(&screen);
    screen.fillScreen(GxEPD_WHITE);
    if (!drawScreen(argv[2] + 7)) {
      fprintf(stderr, "unknown screen %s\n", argv[2] + 7);
      return 1;
    }
    writePbm(screen, out);
    return 0;
  }
  if (argc > 2 && std::strncmp(argv[2], "v1;", 3) == 0) {  // a custom layout (box string)
    snprintf(layout_template, sizeof(layout_template), "custom");
    snprintf(layout_boxes, sizeof(layout_boxes), "%s", argv[2]);
  } else if (argc > 2) {
    snprintf(layout_template, sizeof(layout_template), "%s", argv[2]);
  }
  if (argc > 4 && std::string(argv[4]) == "stale") {  // weather and calendar not updated for a day
    serviceStates[(int)Service::Weather].lastOk = RENDER_TIME - 86400;
    serviceStates[(int)Service::Calendar].lastOk = RENDER_TIME - 86400;
  }
  if (argc > 4 && std::string(argv[4]).rfind("12h", 0) == 0) clock_24h = false;
  if (argc > 4 && std::string(argv[4]) == "empty") renderSample = 1;
  // The waste box's pickups (today, tomorrow two kinds, then more); "waste-evening" at 19:01
  // with the status bar's "Morgen: …".
  if (argc > 4 && std::string(argv[4]).rfind("waste", 0) == 0) {
    if (std::string(argv[4]) == "waste-evening") RENDER_TIME += 9 * 3600 + 20 * 60;
    snprintf(waste_url, sizeof(waste_url), "https://api.abfall.io/?mode=export&timeperiod=20260101-20261231&type=ics");
    const long today = personal::dayNumber(localToday());
    const struct { int in; const char* title; } pickups[] = {{0, "Restabfall"}, {1, "Gelber Sack"}, {1, "Altpapier"},
                                                           {3, "Bioabfall"}, {9, "Glas"}, {12, "Sperrmüll"}};
    for (const auto& p : pickups) waste::add(wasteList, today + p.in, p.title, today);
  }
  if (argc > 4 && std::string(argv[4]) == "jan27") RENDER_TIME = 1799052080;  // Mon 2027-01-04 09:41
  if (argc > 4 && std::string(argv[4]).rfind("holiday", 0) == 0) RENDER_TIME = 1799224880;  // Wed 2027-01-06 09:41
  if (argc > 4 && std::string(argv[4]) == "night") {  // the status bar's note at night
    power::Plan p;
    p.mode = power::Mode::Night;
    power::note(p, 1, power::DEFAULT_QUIET_TO, powerNote, sizeof(powerNote), ui_lang);
  }
  const std::string variant = argc > 4 ? argv[4] : "";
  // "...-beta": a device on the beta channel (the status bar adds the build number to the version).
  if (variant == "beta" || (variant.size() > 5 && variant.compare(variant.size() - 5, 5, "-beta") == 0)) otaBeta = true;
  if (variant == "update-waiting") {  // a newer release waits for a double tap, its version unknown
    otaAvailBuild = FW_BUILD + 1;
    otaAvailVersion[0] = '\0';
  }
  if (variant.find("saver") != std::string::npos) {
    power::Plan p;
    p.saverOn = true;
    p.stepMin = power::SAVER_INTERVAL_MIN;
    power::note(p, 1, power::DEFAULT_QUIET_TO, powerNote, sizeof(powerNote), ui_lang);
  }
  if (argc > 4 && std::string(argv[4]) == "problems") {  // weather place missing, calendar failing
    weather_location[0] = '\0';
    problems = PROBLEM_CALENDAR | PROBLEM_WEATHER;
    icsFailedMask = 0x02;  // calendar link 2
  }
  if (argc > 4 && (std::string(argv[4]) == "printing" || std::string(argv[4]) == "printer-idle")) {
    // A printer with two AMS units, printing or idle; idle without a MakerWorld id so
    // the box shows the printer's own view.
    const bool printing = std::string(argv[4]) == "printing";
    renderPrinting = printing;
    if (!printing) makerworld_uid[0] = '\0';
    bambu::PrinterStatus& p = printer;
    p = bambu::PrinterStatus();
    snprintf(p.gcode_state, sizeof(p.gcode_state), "%s", printing ? "RUNNING" : "IDLE");
    p.percent = printing ? 42 : 0;
    p.remainTime = printing ? 95 : 0;
    p.layer_num = printing ? 76 : 0;
    p.total_layer_num = printing ? 180 : 0;
    p.bed_temp = printing ? 60 : 24;
    p.nozzle_temp = printing ? 220 : 26;
    p.amsCount = 2;
    if (printing) {  // one message from the AMS (the tall box has a line for it)
      p.hmsCount = 1;
      p.hms[0] = bambu::Hms{0x07002000u, 0x00020001u};
    }
    const struct { int remain; const char* type; const char* brand; uint32_t color; } trays[2][4] = {
        {{80, "PLA", "PLA Basic", 0xFF6A13FF}, {-1, "PETG", "PETG HF", 0x000000FF}, {-1, "", "", 0},
         {55, "PLA", "PLA Matte", 0xFFFFFFFF}},
        {{20, "TPU", "TPU for AMS", 0x0A2989FF}, {100, "PLA", "PLA Silk+", 0xC12E1FFF}, {65, "ABS", "ABS", 0x898989FF},
         {35, "PLA", "PLA Basic", 0x00AE42FF}}};
    for (int a = 0; a < 2; a++) {
      p.ams[a].humidity = a ? 41 : 38;
      p.ams[a].temp = a ? 23.0f : 24.5f;
      p.ams[a].trayCount = 4;
      for (int j = 0; j < 4; j++) {
        bambu::Tray& tr = p.ams[a].trays[j];
        tr.remain = trays[a][j].remain;
        snprintf(tr.tray_type, sizeof(tr.tray_type), "%s", trays[a][j].type);
        snprintf(tr.brand, sizeof(tr.brand), "%s", trays[a][j].brand);
        tr.color = trays[a][j].color;
      }
    }
  }
  if (argc > 4 && std::string(argv[4]) == "screens") {  // three screens, the second shown
    screen_count = 3;
    screenShown = 1;
  }
  const bool sleepVariant = argc > 4 && std::string(argv[4]) == "sleep";
  if (argc > 4 && std::string(argv[4]) == "printer-off") {  // switched off, no MakerWorld id
    printerOff = true;
    makerworld_uid[0] = '\0';
  }
  if (argc > 4 && std::string(argv[4]) == "long") renderSample = 2;
  if (argc > 4 && std::string(argv[4]) == "12h1258") RENDER_TIME += 3 * 3600 + 17 * 60;  // 12:58, widest 12 h
  if (argc > 3) {
    std::string hide = argv[3];
    for (int w = 0; w < layouts::WIDGET_COUNT; w++) {
      std::string key = widgetInfo(static_cast<layouts::WidgetId>(w)).key;
      if (("," + hide + ",").find("," + key + ",") != std::string::npos)
        widget_show_mask &= ~layouts::widgetBit(static_cast<layouts::WidgetId>(w));
    }
  }

  GFXcanvas1 screen(800, 480);
  setCanvas(&screen);
  sampleData();
  if (argc > 4 && std::string(argv[4]) == "holiday") {  // a trip that began before today
    for (int i = cal.eventCount; i > 0; i--) cal.next24hEvents[i] = cal.next24hEvents[i - 1];
    CalEventItem& trip = cal.next24hEvents[0];
    snprintf(trip.title, sizeof(trip.title), "%s", "Skiurlaub");
    trip.start = RENDER_TIME - 2 * 86400;
    trip.end = RENDER_TIME + 3 * 86400;
    trip.allDay = true;
    cal.eventCount++;
  }

  // The full refresh of the wake cycle (src/core/App.cpp), everything due.
  loadLayout();
  canvas().fillScreen(GxEPD_WHITE);
  FullScreenParts parts;
  parts.printer = parts.weather = parts.agenda = parts.stocks = parts.month = parts.tracking = true;
  parts.printView = showPrintView();  // the "printing" variants draw the printer view
  if (argc > 4 && std::string(argv[4]) == "picture") {  // a picture (RENDER_PICTURE=picture.bin) or stripes
    static uint8_t pic[picture::BYTES];
    const char* path = getenv("RENDER_PICTURE");
    FILE* f = path ? fopen(path, "rb") : nullptr;
    if (!f || fread(pic, 1, sizeof(pic), f) != sizeof(pic))
      for (size_t i = 0; i < sizeof(pic); i++) pic[i] = ((i / 100) / 8 + i % 100) % 4 == 0 ? 0xF0 : 0x00;
    if (f) fclose(f);
    picture::Meta meta;
    snprintf(meta.title, sizeof(meta.title), "Salome Dancing Before Herod");
    snprintf(meta.artist, sizeof(meta.artist), "Jan Saenredam, 1590/1600");
    drawPicture(pic, meta);
  }
  if (sleepVariant) drawSleepScreen(6 * 60);  // the night's sleep screen
  else drawFullScreen(parts);

  writePbm(screen, out);
  fprintf(stderr, "wrote %s\n", out);
  return 0;
}

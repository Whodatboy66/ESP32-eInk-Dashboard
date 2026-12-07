// The data widgets (stage 7b, own code): "Heute und morgen", stocks, weather, parcels, MakerWorld,
// plus the layout table and the data globals (Widgets.h). Places and sizes as in the earlier builds.
#include "Widgets.h"
#include "../core/RealTime.h"

#include <Preferences.h>
#include <math.h>

#include "../core/CivilDate.h"
#include "../core/Holidays.h"
#include "../i18n/Dates.h"
#include "../personal/PersonalText.h"
#include "../personal/UserStore.h"
#include "../services/Bambu.h"
#include "AgendaDays.h"
#include "Dashboard.h"
#include "FlightText.h"
#include "DataColumns.h"
#include "WeatherLayout.h"
#include "../services/ServiceParsers.h"
#include "MonthView.h"
#include "TextFit.h"
#include "PrinterLayout.h"
#include "Registry.h"

// ---- Data ----
LayoutItem layout[MAXLAYOUTS];
int layoutCount = 0;
MakerWorld makerworld;  // NVS: survives a reset too (stocks, weather, printer: src/core/DataStore.cpp)
// Kept in deep sleep: the agenda and the flight countdown redraw without a download; delivered
// parcels expire between downloads.
RTC_DATA_ATTR LiveFlight liveFlight;
RTC_DATA_ATTR CalEvents cal;
RTC_DATA_ATTR TrackingItem tracking[MAX_TRACKING];
RTC_DATA_ATTR int trackingCount = 0;
RTC_DATA_ATTR waste::List wasteList;  // stage 10: read once a day (App.cpp)

namespace {

constexpr int CLASSIC_DAY_W = 100;  // Classic's weather row: one day

// The weekday (0 = Sunday) n days after now, taken at noon (no daylight saving edge).
int weekdayIn(time_t now, int n) {
  struct tm d;
  localtime_r(&now, &d);
  d.tm_mday += n;
  d.tm_hour = 12;
  d.tm_isdst = -1;
  mktime(&d);
  return d.tm_wday;
}

constexpr int16_t ICON_TEXT_GAP = 24;  // a plane icon, then the text

int16_t drawText(int16_t x, int16_t y, const char* text) {
  drawSparseString(&epaperFont, x, y, text, GxEPD_BLACK);
  return x + getSparseStringWidth(&epaperFont, text);
}

// "Keine Daten" in two lines in the middle of the box.
void drawUnavailable(const LayoutItem* item) {
  int cx = item->PosX + item->Width / 2, cy = item->PosY + item->Height / 2;
  drawSparseStringCentered(&epaperFont, cx, cy - 8, tr(i18n::S::Unavailable1), GxEPD_BLACK);
  drawSparseStringCentered(&epaperFont, cx, cy + 10, tr(i18n::S::Unavailable2), GxEPD_BLACK);
}

// A small plane (about 18 x 14 px) pointing right, centred on a text line with baseline y.
void drawPlaneIcon(int16_t x, int16_t y) {
  int16_t cy = y - 6;
  canvas().fillRect(x + 1, cy - 1, 15, 3, GxEPD_BLACK);                           // body
  canvas().fillTriangle(x + 16, cy - 1, x + 16, cy + 1, x + 18, cy, GxEPD_BLACK);  // nose
  canvas().fillTriangle(x + 6, cy, x + 11, cy, x + 5, cy - 7, GxEPD_BLACK);        // wings
  canvas().fillTriangle(x + 6, cy, x + 11, cy, x + 5, cy + 7, GxEPD_BLACK);
  canvas().fillTriangle(x + 1, cy, x + 4, cy, x + 1, cy - 4, GxEPD_BLACK);         // tail
}

bool isLiveFlight(const CalEventItem& ev) {
  return liveFlight.valid && ev.start == liveFlight.calStart && isFlightTitle(ev.title);
}

// One agenda entry at baseline y: time (or "Ganztägig") and title; a flight with its plane, the
// countdown to the real departure, and a second line with the live status. Returns the next y.
int drawEntry(const LayoutItem* item, const CalEventItem& ev, int y, time_t now) {
  const bool live = isLiveFlight(ev);
  char when[32], line[CFG_CAL_TITLE_MAX + 64];
  if (live && liveFlight.depScheduled && liveFlight.arrScheduled)  // the real times, delays included
    formatTimeRange(liveFlight.depActual ? liveFlight.depActual : liveFlight.depScheduled,
                    liveFlight.arrActual ? liveFlight.arrActual : liveFlight.arrScheduled, when, sizeof(when));
  else if (ev.allDay)
    snprintf(when, sizeof(when), "%s", tr(i18n::S::AllDay));
  else
    formatTimeRange(ev.start, ev.end, when, sizeof(when));
  int n = snprintf(line, sizeof(line), "%s %s", when, ev.title);
  int16_t x = item->PosX;
  const bool flight = isFlightTitle(ev.title);
  if (flight) {
    drawPlaneIcon(x, y);
    x += ICON_TEXT_GAP;
    time_t departs = ev.start;
    if (liveFlight.valid && ev.start == liveFlight.calStart)
      departs = liveFlight.depActual ? liveFlight.depActual : liveFlight.depScheduled;
    if (departs > now && n > 0 && n < (int)sizeof(line)) {
      char countdown[24];
      i18n::formatCountdown((long)(departs - now), ui_lang, countdown, sizeof(countdown));
      snprintf(line + n, sizeof(line) - n, "  %s", countdown);
    }
  }
  drawText(x, y, line);
  if (flight && liveFlight.valid && ev.start == liveFlight.calStart && y + LIST_LINE_H <= item->PosY + item->Height) {
    y += LIST_LINE_H;
    char status[96];
    flighttext::liveStatus(liveFlight, ui_lang, status, sizeof(status));
    drawText(x, y, status);
  }
  return y + LIST_LINE_H;
}

const char* parcelStatus(int status) {
  using i18n::S;
  switch (status) {
    case -1: case 0: case 1: return tr(S::TrackChecking);
    case 2: return tr(S::TrackNoInfo);
    case 3: return tr(S::TrackInTransit);
    case 4: return tr(S::TrackPickup);
    case 5: return tr(S::TrackDelivered);
    case 6: return tr(S::TrackNotDelivered);
    case 7: return tr(S::TrackError);
    case 8: return tr(S::TrackPreparing);
    case 9: return tr(S::TrackEnded);
    default: return tr(S::TrackUnknown);
  }
}

uint32_t parcelIcon(int status) {
  if (status == 3 || status == 8) return MDI_TRUCK;  // in transit, out for delivery
  if (status == 5) return MDI_PACKAGE_DELIVERED;
  if (status == 6 || status == 7) return MDI_ALERT;
  return MDI_PACKAGE;
}

Preferences makerWorldPrefs;

}  // namespace

// ---- Shared ----

LayoutItem headed(const LayoutItem& item, const char* title) {
  if (!layouts::wantsHeading(!item.Grid, item.Height)) return item;
  drawSparseString(&Heading_22, item.PosX, item.PosY + 20, title, GxEPD_BLACK);
  canvas().drawFastHLine(item.PosX, item.PosY + 26, item.Width - 8, GxEPD_BLACK);
  LayoutItem body = item;
  body.PosY += layouts::HEADING_H;
  body.Height -= layouts::HEADING_H;
  return body;
}

LayoutItem* getLayout(uint16_t id) {
  for (int i = 0; i < layoutCount; i++)
    if (layout[i].ID == id) return &layout[i];
  return nullptr;
}

void formatTimeRange(time_t start, time_t end, char* buf, size_t bufLen) {
  if (!buf || !bufLen) return;
  struct tm a, b;
  localtime_r(&start, &a);
  localtime_r(&end, &b);
  snprintf(buf, bufLen, "%02d:%02d-%02d:%02d", a.tm_hour, a.tm_min, b.tm_hour, b.tm_min);
}

bool isFlightTitle(const char* title) { return flighttext::isFlightTitle(title); }
bool extractFlightNumber(const char* title, char* out, size_t outSize) {
  return flighttext::extractFlightNumber(title, out, outSize);
}

// ---- "Heute und morgen" ----

void gCalWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::HeadAgenda));
  item = &body;
  const time_t now = time(nullptr);
  int y = item->PosY + 16;  // the first baseline
  bool firstLine = true;

  // A flight later than tomorrow (not in the list) is pinned on top with a countdown.
  const CalEventItem& flight = cal.nextFlight;
  bool listed = false;
  for (int i = 0; i < cal.eventCount; i++) listed = listed || cal.next24hEvents[i].start == flight.start;
  if (flight.start > now && !listed) {
    char countdown[24], line[CFG_CAL_TITLE_MAX + 40];
    i18n::formatCountdown((long)(flight.start - now), ui_lang, countdown, sizeof(countdown));
    snprintf(line, sizeof(line), "%s  %s", flight.title, countdown);
    drawPlaneIcon(item->PosX, y);
    drawText(item->PosX + ICON_TEXT_GAP, y, line);
    y += LIST_LINE_H;
    firstLine = false;
  }

  // The days of the entries, plus today / tomorrow when they are public holidays (AgendaDays.h);
  // such a day starts with "★ Heilige Drei Könige". Day numbers, not "+24 h" (DST).
  auto dayKey = [](time_t at) {
    struct tm lt;
    localtime_r(&at, &lt);
    return personal::dayNumber(personal::Date{lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday});
  };
  const bool clockSet = now > REAL_TIME;  // before NTP: no holidays (no "Neujahr" in 1970)
  const holidays::State state = (holidays_on && clockSet) ? holidays::parseState(holiday_state) : holidays::State::None;
  auto holidayOf = [&](long key, holidays::Holiday* h) {
    int hy, hm, hd;
    civil::civilFromDays(key, hy, hm, hd);
    return holidays::holidayOn(hy, hm, hd, state, h);
  };
  const long today = clockSet ? dayKey(now) : 0;
  const int ne = cal.eventCount < 10 ? cal.eventCount : 10;
  long evDays[10];
  for (int i = 0; i < ne; i++) evDays[i] = dayKey(cal.next24hEvents[i].start);
  agenda::Day days[12];
  const int nd = agenda::plan(evDays, ne, today, today && holidayOf(today, nullptr), today && holidayOf(today + 1, nullptr), days, 12);
  const int bottom = item->PosY + item->Height;
  bool full = false;
  for (int d = 0; d < nd && !full; d++) {
    if (!firstLine) y += 5;  // a small gap between days
    firstLine = false;
    if (y > bottom) break;
    int dy, dm, dd;
    civil::civilFromDays(days[d].key, dy, dm, dd);
    const struct tm t = i18n::dateTm(dy, dm, dd, civil::weekdayMonday0(days[d].key));
    char header[40];
    i18n::formatDayHeader(t, ui_lang, header, sizeof(header));
    drawText(item->PosX, y, header);
    y += LIST_LINE_H + 5;
    holidays::Holiday h;
    if (days[d].holiday && y <= bottom && holidayOf(days[d].key, &h)) {
      drawHolidayStar(item->PosX, y - 10);
      drawText(item->PosX + 14, y, tr(h.name));
      y += LIST_LINE_H;
    }
    for (int i = 0; i < ne && !full; i++) {
      if (evDays[i] != days[d].key) continue;
      if (y > bottom) full = true;  // stop before spilling into the box below
      else y = drawEntry(item, cal.next24hEvents[i], y, now);
    }
  }
  drawStaleMark(item, Service::Calendar);
}

// ---- Stocks ----

void stockWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WStocks));
  item = &body;
  if (stockCount <= 0) {
    drawUnavailable(item);
    return;
  }
  // Stage 8: columns from the box width (DataColumns.h): name, price and the day's change
  // right-aligned, the day's range where there is room.
  const datacols::StockColumns c = datacols::stockColumns(item->Width);
  auto right = [](int xRight, int y, const char* s) { drawText(xRight - getSparseStringWidth(&epaperFont, s), y, s); };
  int y = item->PosY + LIST_LINE_H;
  char buf[40];
  for (int i = 0; i < stockCount; i++) {
    const StockItem& s = stocks[i];
    uint32_t arrow = s.price > s.prevClose ? MDI_ARROW_UP : s.price < s.prevClose ? MDI_ARROW_DOWN : MDI_EQUAL;
    drawSparseChar(&MDI_22_Sparse, item->PosX, y, arrow, GxEPD_BLACK);
    drawFittedString(item->PosX + c.nameX, y, c.nameEnd - c.nameX - 6, s.name, GxEPD_BLACK);  // "..." before the price
    snprintf(buf, sizeof(buf), "%.2f", s.price);
    i18n::localizeNumber(buf, ui_lang);
    right(item->PosX + c.priceRight, y, buf);
    datacols::changeText(s.price, s.prevClose, buf, sizeof(buf));
    i18n::localizeNumber(buf, ui_lang);
    right(item->PosX + c.changeRight, y, buf);
    if (c.rangeX) {
      snprintf(buf, sizeof(buf), "%.2f - %.2f", s.dayLow, s.dayHigh);
      i18n::localizeNumber(buf, ui_lang);
      drawText(item->PosX + c.rangeX, y, buf);
    }
    y += LIST_LINE_H;
  }
  drawStaleMark(item, Service::Stocks);
}

// ---- Weather ----

// Classic's fixed place (and any pixel layout): the days in a row, as before stage 8.
static void weatherDaysClassic(LayoutItem* item) {
  // Vertically centred (the original 105 px place had the icons 63 px down). With room (grid
  // boxes, 150 px) the weekday goes above each icon: label, icon and temperatures need about 120 px.
  const bool dayLabels = item->Height >= 125;
  const int y = dayLabels ? item->PosY + 85 + (item->Height - 119) / 2 : item->PosY + 63 + (item->Height - 105) / 2;
  const time_t now = time(nullptr);
  int days = layouts::weatherDaysFor(item->Width, CLASSIC_DAY_W);
  if (days > weather.count) days = weather.count;
  char buf[32];
  for (int i = 0; i < days; i++) {
    const WeatherDay& w = weather.day[i];
    const int x = item->PosX + i * CLASSIC_DAY_W, cx = x + 40;
    if (dayLabels && now > REAL_TIME) {  // "Fr" / "Fri"; the first day is today
      drawSparseStringCentered(&epaperFont, cx, y - 73, i18n::weekdayShort(weekdayIn(now, i), ui_lang), GxEPD_BLACK);
    }
    drawSparseChar(&MDI_80_Sparse, x, y, w.icon, GxEPD_BLACK);
    wxlayout::maxMinText(w.temp_max, w.temp_min, buf, sizeof(buf));
    drawSparseStringCentered(&epaperFont, cx, y + 30, buf, GxEPD_BLACK);
  }
}

namespace {

// A temperature in the clock digits ("5°", "-3°"): the digits have no minus or degree sign, drawn here.
// Returns the x after it.
int drawBigTemp(const SparseGFXfont* font, int x, int baseline, float value, int size) {
  int v = (int)lroundf(value);
  if (v < 0) {
    canvas().fillRect(x, baseline - size * 45 / 100, size * 30 / 100, size / 10 + 1, GxEPD_BLACK);
    x += size * 38 / 100;
  }
  char num[8];
  snprintf(num, sizeof(num), "%d", v < 0 ? -v : v);
  drawSparseString(font, x, baseline, num, GxEPD_BLACK);
  x += getSparseStringWidth(font, num) + size / 14;
  // The ring at the digits' cap height (about 0.73 of the size), its stroke about a 28th of it.
  const int r = size / 10 + 2, cy = baseline - size * 73 / 100 + r;
  for (int k = 0; k < size / 28 + 2; k++) canvas().drawCircle(x + r, cy, r - k, GxEPD_BLACK);
  return x + 2 * r + 4;
}

const char* wxCondition(int code) { return tr(svc::weatherText(code)); }

// A text in a larger font when it fits maxW, else in the text font cut with "…".
void fitText(const SparseGFXfont* font, int x, int y, int maxW, const char* text) {
  if (getSparseStringWidth(font, text) <= maxW) drawSparseString(font, x, y, text, GxEPD_BLACK);
  else drawFittedString(x, y, maxW, text, GxEPD_BLACK);
}

// "9° / 2°" (max / min).
void maxMin(const WeatherDay& d, char* out, size_t cap) {
  char a[8], b[8];
  wxlayout::tempText(d.temp_max, a, sizeof(a));
  wxlayout::tempText(d.temp_min, b, sizeof(b));
  snprintf(out, cap, "%s / %s", a, b);
}

// "08:04".
void hmText(int minutes, char* out, size_t cap) { snprintf(out, cap, "%02d:%02d", minutes / 60, minutes % 60); }

// A large value (WxValue_44) with its label under it; returns the x after the wider of both.
int bigValue(int x, int base, const char* value, const char* label) {
  drawSparseString(&WxValue_44, x, base, value, GxEPD_BLACK);
  drawSparseString(&epaperFont, x, base + 22, label, GxEPD_BLACK);
  const int a = getSparseStringWidth(&WxValue_44, value), b = getSparseStringWidth(&epaperFont, label);
  return x + (a > b ? a : b);
}

// The sunrise / sunset and the wind line under a large temperature (Full, wide Panel).
void sunAndWind(int x, int y) {
  const WeatherNow& n = weather.now;
  const WeatherDay& d = weather.day[0];
  char buf[48];
  int cx = x;
  if (d.sunrise >= 0) {
    hmText(d.sunrise, buf, sizeof(buf));
    drawSparseChar(&MDI_22_Sparse, cx, y + 2, MDI_SUNRISE, GxEPD_BLACK);
    cx = drawText(cx + 26, y, buf) + 18;
  }
  if (d.sunset >= 0) {
    hmText(d.sunset, buf, sizeof(buf));
    drawSparseChar(&MDI_22_Sparse, cx, y + 2, MDI_SUNSET, GxEPD_BLACK);
    drawText(cx + 26, y, buf);
  }
  if (!n.valid) return;
  snprintf(buf, sizeof(buf), "%.0f km/h %s  \xC2\xB7  %s %.0f", n.wind, wxlayout::compass(n.windDir, ui_lang == i18n::Lang::De),
           tr(i18n::S::WxGusts), n.gust);
  drawSparseChar(&MDI_22_Sparse, x, y + 30, MDI_WIND, GxEPD_BLACK);
  drawText(x + 26, y + 28, buf);
}

// The weather now in area a. Huge / big: the temperature in 180 / 110 px digits, the condition in the
// larger text, sunrise / sunset and wind under it. Otherwise (Mini, Row, the narrow Panel): icon,
// 64 px temperature, the feeling and rain chance next to it where there is room, condition, max / min.
void drawWeatherNow(const LayoutItem* item, const wxlayout::Geometry& g) {
  const wxlayout::Area& a = g.now;
  const int x = item->PosX + a.x, y = item->PosY + a.y;
  const WeatherNow& n = weather.now;
  const WeatherDay& today = weather.day[0];
  const uint32_t icon = n.valid ? n.icon : today.icon;
  const float temp = n.valid ? n.temp : today.temp_max;
  const int code = n.valid ? n.code : today.weather_code;
  char buf[48];
  if (g.hugeDigits) {
    drawSparseChar(&MDI_80_Sparse, x + 20, y + 140, icon, GxEPD_BLACK);
    drawBigTemp(&ClockDigits_180, x + 130, y + 170, temp, 180);
    sunAndWind(x + 24, y + 218);
    canvas().drawFastVLine(item->PosX + g.side.x - 8, y + 16, a.h - 32, GxEPD_BLACK);
    return;
  }
  if (g.bigDigits) {
    drawSparseChar(&MDI_80_Sparse, x + 6, y + 100, icon, GxEPD_BLACK);
    drawBigTemp(&ClockDigits_110, x + 100, y + 108, temp, 110);
    fitText(&WxText_30, x + 8, y + 160, a.w - 16, wxCondition(code));
    sunAndWind(x + 8, y + 196);
    canvas().drawFastVLine(x + a.w - 6, y + 12, a.h - 24, GxEPD_BLACK);
    return;
  }
  drawSparseChar(&MDI_80_Sparse, x, y + 88, icon, GxEPD_BLACK);
  const int tx = drawBigTemp(&ClockDigits_64, x + 88, y + 80, temp, 64);
  if (!g.details.h && a.w - (tx - x) >= 120 && n.valid) {  // room right of it (no details below): feeling, rain
    char t1[8];
    wxlayout::tempText(n.feels, t1, sizeof(t1));
    snprintf(buf, sizeof(buf), "%s %s", tr(i18n::S::WxFeels), t1);
    drawSparseString(&epaperFont, tx + 4, y + 52, buf, GxEPD_BLACK);
    if (today.rainChance >= 0) {
      snprintf(buf, sizeof(buf), "%d %%", today.rainChance);
      drawSparseChar(&MDI_22_Sparse, tx + 4, y + 80, MDI_UMBRELLA, GxEPD_BLACK);
      drawSparseString(&epaperFont, tx + 30, y + 78, buf, GxEPD_BLACK);
    }
  }
  drawFittedString(x + 4, y + 114, a.w - 8, wxCondition(code), GxEPD_BLACK);
  maxMin(today, buf, sizeof(buf));
  drawSparseString(&epaperFont, x + 4, y + 138, buf, GxEPD_BLACK);
}

// Full: the column right of the temperature: feels like; humidity and dew point; the condition now.
void drawWeatherSide(const LayoutItem* item, const wxlayout::Area& a) {
  const WeatherNow& n = weather.now;
  const int x = item->PosX + a.x + 4, y = item->PosY + a.y;
  char v[16];
  if (n.valid) {
    drawSparseChar(&MDI_22_Sparse, x, y + 52, MDI_THERMOMETER, GxEPD_BLACK);
    wxlayout::tempText(n.feels, v, sizeof(v));
    bigValue(x + 28, y + 52, v, tr(i18n::S::WxFeels));
    drawSparseChar(&MDI_22_Sparse, x, y + 144, MDI_HUMIDITY, GxEPD_BLACK);
    snprintf(v, sizeof(v), "%d%%", (int)n.humidity);
    const int ex = bigValue(x + 28, y + 144, v, tr(i18n::S::WxHumidity));
    wxlayout::tempText(n.dew, v, sizeof(v));
    bigValue(ex + 18, y + 144, v, tr(i18n::S::WxDew));
  }
  const int code = n.valid ? n.code : weather.day[0].weather_code;
  drawSparseChar(&MDI_22_Sparse, x, y + 226, n.valid ? weather.now.icon : weather.day[0].icon, GxEPD_BLACK);
  fitText(&Heading_22, x + 28, y + 222, a.w - 36, wxCondition(code));  // "jetzt" under it
  drawSparseString(&epaperFont, x + 28, y + 244, tr(i18n::S::WxNow), GxEPD_BLACK);
}

// The details grid: icon, value, label, in columns; what the now block and the outlook don't show.
void drawWeatherDetails(const LayoutItem* item, const wxlayout::Geometry& g) {
  const WeatherNow& n = weather.now;
  const WeatherDay& d = weather.day[0];
  struct Item {
    uint32_t icon;
    char value[24];
    i18n::S label;
  } items[8];
  int count = 0;
  auto add = [&](uint32_t icon, i18n::S label, const char* value) {
    if (count >= 8) return;
    items[count].icon = icon;
    items[count].label = label;
    snprintf(items[count].value, sizeof(items[count].value), "%s", value);
    count++;
  };
  char v[24];
  if (n.valid) {
    wxlayout::tempText(n.feels, v, sizeof(v));
    add(MDI_THERMOMETER, i18n::S::WxFeels, v);
    snprintf(v, sizeof(v), "%d %%", (int)n.humidity);
    add(MDI_HUMIDITY, i18n::S::WxHumidity, v);
    wxlayout::tempText(n.dew, v, sizeof(v));
    add(MDI_WATER, i18n::S::WxDew, v);
  }
  const bool nowHasSunWind = g.bigDigits;  // the wide Panel's now block shows them already
  if (n.valid && !nowHasSunWind) {
    snprintf(v, sizeof(v), "%.0f %s", n.wind, wxlayout::compass(n.windDir, ui_lang == i18n::Lang::De));
    add(MDI_WIND, i18n::S::WxWind, v);
  }
  if (!nowHasSunWind && d.sunrise >= 0) {
    hmText(d.sunrise, v, sizeof(v));
    add(MDI_SUNRISE, i18n::S::WxSunrise, v);
  }
  if (!nowHasSunWind && d.sunset >= 0) {
    hmText(d.sunset, v, sizeof(v));
    add(MDI_SUNSET, i18n::S::WxSunset, v);
  }
  if (n.valid) {
    snprintf(v, sizeof(v), "%d %%", (int)n.cloud);
    add(MDI_CLOUDY, i18n::S::WxCloud, v);
  }
  const int cap = wxlayout::detailCapacity(g), colW = g.details.w / g.detailCols;
  for (int i = 0; i < count && i < cap; i++) {
    const int col = i % g.detailCols, row = i / g.detailCols;
    const int x = item->PosX + g.details.x + 8 + col * colW, y = item->PosY + g.details.y + 6 + row * wxlayout::DETAIL_ROW;
    drawSparseChar(&MDI_22_Sparse, x, y + 26, items[i].icon, GxEPD_BLACK);
    drawSparseString(&Heading_22, x + 28, y + 22, items[i].value, GxEPD_BLACK);
    drawSparseString(&epaperFont, x + 28, y + 40, tr(items[i].label), GxEPD_BLACK);
  }
}

// Today and tomorrow as two rows. Wide (Full): condition in the large text, then UV, rain and min / max
// as large values in columns with lines between; narrow: condition, then one line with the values.
void drawWeatherOutlook(const LayoutItem* item, const wxlayout::Area& a) {
  const int x0 = item->PosX + a.x, y0 = item->PosY + a.y, rowH = a.h / 2;
  const bool wide = a.w >= 600;
  char v[24], w2[24];
  for (int r = 0; r < 2 && r < weather.count; r++) {
    const WeatherDay& d = weather.day[r];
    const int y = y0 + r * rowH;
    const i18n::S label = r == 0 ? i18n::S::WxToday : i18n::S::WxTomorrow;
    canvas().drawFastHLine(x0 + 4, y + 2, a.w - 10, GxEPD_BLACK);
    if (wide) {
      drawSparseChar(&MDI_22_Sparse, x0 + 8, y + 40, d.icon, GxEPD_BLACK);
      fitText(&WxText_30, x0 + 38, y + 42, 290, wxCondition(d.weather_code));
      drawSparseString(&epaperFont, x0 + 38, y + 64, tr(label), GxEPD_BLACK);
      const int cols[3] = {x0 + 350, x0 + 480, x0 + 620};
      for (int c : cols) canvas().drawFastVLine(c - 14, y + 12, rowH - 20, GxEPD_BLACK);
      drawSparseChar(&MDI_22_Sparse, cols[0], y + 42, MDI_UV, GxEPD_BLACK);
      snprintf(v, sizeof(v), "%.0f", d.uv);
      bigValue(cols[0] + 28, y + 44, v, tr(i18n::S::WxUv));
      drawSparseChar(&MDI_22_Sparse, cols[1], y + 42, MDI_UMBRELLA, GxEPD_BLACK);
      snprintf(v, sizeof(v), "%d%%", d.rainChance < 0 ? 0 : d.rainChance);
      bigValue(cols[1] + 28, y + 44, v, tr(i18n::S::WxChance));
      drawSparseChar(&MDI_22_Sparse, cols[2], y + 42, MDI_THERMOMETER, GxEPD_BLACK);
      wxlayout::tempText(d.temp_min, v, sizeof(v));
      wxlayout::tempText(d.temp_max, w2, sizeof(w2));
      const int mx = bigValue(cols[2] + 26, y + 44, v, tr(i18n::S::WxMin));
      bigValue(mx + 14, y + 44, w2, tr(i18n::S::WxMax));
    } else {
      drawSparseChar(&MDI_22_Sparse, x0 + 6, y + 28, d.icon, GxEPD_BLACK);
      char head[64];
      snprintf(head, sizeof(head), "%s: %s", tr(label), wxCondition(d.weather_code));
      drawFittedString(x0 + 34, y + 26, a.w - 40, head, GxEPD_BLACK);
      int cx = x0 + 34;
      snprintf(v, sizeof(v), "%.0f", d.uv);
      drawSparseChar(&MDI_22_Sparse, cx, y + 54, MDI_UV, GxEPD_BLACK);
      cx = drawText(cx + 24, y + 52, v) + 16;
      snprintf(v, sizeof(v), "%d %%", d.rainChance < 0 ? 0 : d.rainChance);
      drawSparseChar(&MDI_22_Sparse, cx, y + 54, MDI_UMBRELLA, GxEPD_BLACK);
      cx = drawText(cx + 24, y + 52, v) + 16;
      maxMin(d, v, sizeof(v));
      drawSparseChar(&MDI_22_Sparse, cx, y + 54, MDI_THERMOMETER, GxEPD_BLACK);
      drawText(cx + 22, y + 52, v);
    }
  }
}

// The forecast days across a row: weekday, icon, max / min, the rain chance where there is room.
void drawWeatherDays(const LayoutItem* item, const wxlayout::Geometry& g) {
  const int avail = weather.count - g.firstDay;
  const int n = g.dayCount < avail ? g.dayCount : avail;
  if (n <= 0) return;
  const int colW = g.days.w / n, top = item->PosY + g.days.y;
  const time_t now = time(nullptr);
  char buf[32];
  for (int k = 0; k < n; k++) {
    const int i = k + g.firstDay;
    const WeatherDay& w = weather.day[i];
    const int cx = item->PosX + g.days.x + k * colW + colW / 2;
    if (now > REAL_TIME) {
      drawSparseStringCentered(&epaperFont, cx, top + 18, i ? i18n::weekdayShort(weekdayIn(now, i), ui_lang) : tr(i18n::S::WxToday),
                               GxEPD_BLACK);
    }
    drawSparseChar(&MDI_80_Sparse, cx - 40, top + 104, w.icon, GxEPD_BLACK);
    maxMin(w, buf, sizeof(buf));
    drawSparseStringCentered(&epaperFont, cx, top + 128, buf, GxEPD_BLACK);
    if (g.days.h >= 150 && w.rainChance > 0) {
      snprintf(buf, sizeof(buf), "%d %%", w.rainChance);
      drawSparseStringCentered(&epaperFont, cx, top + 147, buf, GxEPD_BLACK);
    }
  }
}

}  // namespace

// The weather box (stage 8, builds 90-91): a design per size (WeatherLayout.h); Classic keeps its row.
void weatherWidget(LayoutItem* item) {
  if (!item) return;
  if (weather.count <= 0) {
    drawUnavailable(item);
    return;
  }
  if (!item->Grid) {
    weatherDaysClassic(item);
  } else {
    const wxlayout::Geometry g = wxlayout::layoutFor(item->Width, item->Height);
    drawWeatherNow(item, g);
    if (g.side.h) drawWeatherSide(item, g.side);
    if (g.details.h) drawWeatherDetails(item, g);
    if (g.outlook.h) drawWeatherOutlook(item, g.outlook);
    if (g.days.h) drawWeatherDays(item, g);
  }
  drawStaleMark(item, Service::Weather, true);
}

// ---- Parcels ----

// Stage 10, the waste box: the next pickups, one a line: the bin's icon, the day, what is picked up.
static uint32_t wasteIcon(waste::Kind k) {
  switch (k) {
    case waste::Kind::Rest: return MDI_BIN;
    case waste::Kind::Bio: return MDI_LEAF;
    case waste::Kind::Paper: return MDI_NEWSPAPER;
    case waste::Kind::Yellow: return MDI_RECYCLE;
    case waste::Kind::Glass: return MDI_BOTTLE;
    default: return MDI_BIN_OUTLINE;
  }
}

void wasteWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::WWaste));
  item = &body;
  const personal::Date today = localToday();
  int y = item->PosY + 18;
  if (wasteList.count == 0 || !today.valid()) {
    drawText(item->PosX, y, tr(i18n::S::WasteNone));
    return;
  }
  const long todayNum = personal::dayNumber(today);
  constexpr int LABEL_COL = 96;  // "Morgen", "Tomorrow", "24.12."
  if (wasteList.p[wasteList.count - 1].day < todayNum) {  // every pickup over (the link failed for days)
    drawText(item->PosX, y, tr(i18n::S::WasteNone));
    return;
  }
  for (int i = 0; i < wasteList.count && y <= item->PosY + item->Height; i++) {
    const waste::Pickup& p = wasteList.p[i];
    if (p.day < todayNum) continue;  // a pickup that's over (the list is read once a day)
    int py, pm, pd;
    civil::civilFromDays(p.day, py, pm, pd);
    personal::Task t;
    t.due = personal::Date{py, pm, pd};
    char label[16];
    personal::dueLabel(t, today, label, sizeof(label), nullptr, ui_lang);
    drawSparseChar(&MDI_22_Sparse, item->PosX, y + 2, wasteIcon(p.kind), GxEPD_BLACK);
    if (p.day == todayNum) drawInverted(item->PosX + 31 + getSparseStringWidth(&epaperFont, label), y, label);
    else drawText(item->PosX + 28, y, label);
    drawFittedString(item->PosX + 28 + LABEL_COL, y, item->Width - 34 - LABEL_COL, waste::nameOf(p, ui_lang), GxEPD_BLACK);
    y += LIST_LINE_H;
  }
}

void wasteNoteNow(char* out, size_t cap) {
  const personal::Date today = localToday();
  const int minute = localMinuteOfDay(time(nullptr));
  if (!today.valid() || minute < 0 || !waste_url[0]) {
    if (cap) out[0] = '\0';
    return;
  }
  waste::tomorrowNote(wasteList, personal::dayNumber(today), minute, ui_lang, out, cap);
}

void trackingWidget(LayoutItem* item) {
  if (!item) return;
  LayoutItem body = headed(*item, tr(i18n::S::HeadTracking));
  item = &body;
  int y = item->PosY + 18;
  if (trackingCount == 0) {
    drawText(item->PosX, y, tr(i18n::S::TrackNone));
    return;
  }
  for (int i = 0; i < trackingCount && y <= item->PosY + item->Height; i++) {
    const TrackingItem& t = tracking[i];
    drawSparseChar(&MDI_22_Sparse, item->PosX, y + 2, parcelIcon(t.status), GxEPD_BLACK);
    // Number (its last 8 characters are enough to recognize it), status and arrival, 10 px apart.
    size_t len = strlen(t.trackNumber);
    int16_t x = drawText(item->PosX + 28, y, len > 8 ? t.trackNumber + len - 8 : t.trackNumber) + 10;
    x = drawText(x, y, parcelStatus(t.status)) + 10;
    if (t.status != 5 && t.estDelivery > 0) {
      struct tm et;
      localtime_r(&t.estDelivery, &et);
      char date[16], eta[48];
      i18n::formatShortDate(et, ui_lang, date, sizeof(date));
      snprintf(eta, sizeof(eta), "%s %s", tr(i18n::S::TrackEta), date);
      // Right-aligned at the box's end where it fits (stage 8 look pass), else after the status.
      const int etaW = getSparseStringWidth(&epaperFont, eta), endX = item->PosX + item->Width - 6 - etaW;
      drawText(endX > x ? endX : x, y, eta);
    }
    y += LIST_LINE_H;
  }
  drawStaleMark(item, Service::Tracking);
}

// ---- MakerWorld ----

void makerWorldWidget(LayoutItem* item) {
  if (!item) return;
  loadMakerWorld();
  // No user id (the stored counters stay in NVS after it is removed: device test 2026-11-25), or no
  // counters yet: the printer's own view (temperatures, AMS, spools, state).
  if (prnlayout::showIdlePrinter(makerworld_uid[0] != '\0', printer_idle) || !makerworld.available) {
    bambuWidget(item);
    return;
  }
  // Two columns of label and number; the number right-aligned at the end of its half.
  const struct {
    i18n::S label;
    long value;
  } stats[] = {{i18n::S::MwLikes, makerworld.likes},   {i18n::S::MwDownloads, makerworld.downloads},
               {i18n::S::MwPrints, makerworld.prints}, {i18n::S::MwCollections, makerworld.collections},
               {i18n::S::MwBoosts, makerworld.boosts}};
  const int half = item->Width / 2 - 4;  // stage 8: two columns from the box width
  for (int i = 0; i < 5; i++) {
    int x = item->PosX + (i % 2) * (half + 4), y = item->PosY + 19 + (i / 2) * LIST_LINE_H;
    if (y > item->PosY + item->Height) break;
    char num[12];
    snprintf(num, sizeof(num), "%ld", stats[i].value);
    drawText(x, y, tr(stats[i].label));
    drawText(x + half - 8 - getSparseStringWidth(&epaperFont, num), y, num);
  }
}

// The counters in NVS ("ePaper"): shown between the hourly downloads.
void saveMakerWorld() {
  makerWorldPrefs.begin("ePaper", false);
  makerWorldPrefs.putInt("mw_likes", makerworld.likes);
  makerWorldPrefs.putInt("mw_downloads", makerworld.downloads);
  makerWorldPrefs.putInt("mw_prints", makerworld.prints);
  makerWorldPrefs.putInt("mw_collections", makerworld.collections);
  makerWorldPrefs.putInt("mw_boosts", makerworld.boosts);
  makerWorldPrefs.putBool("mw_available", makerworld.available);
  makerWorldPrefs.end();
}

void loadMakerWorld() {
  makerWorldPrefs.begin("ePaper", true);
  makerworld.likes = makerWorldPrefs.getInt("mw_likes", 0);
  makerworld.downloads = makerWorldPrefs.getInt("mw_downloads", 0);
  makerworld.prints = makerWorldPrefs.getInt("mw_prints", 0);
  makerworld.collections = makerWorldPrefs.getInt("mw_collections", 0);
  makerworld.boosts = makerWorldPrefs.getInt("mw_boosts", 0);
  makerworld.available = makerWorldPrefs.getBool("mw_available", false);
  makerWorldPrefs.end();
}

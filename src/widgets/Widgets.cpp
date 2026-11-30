// The data widgets (stage 7b, own code): "Heute und morgen", stocks, weather, parcels, MakerWorld,
// plus the layout table and the data globals (Widgets.h). Places and sizes as in the earlier builds.
#include "Widgets.h"

#include <Preferences.h>
#include <math.h>

#include "../core/CivilDate.h"
#include "../core/Holidays.h"
#include "../i18n/Dates.h"
#include "../personal/PersonalText.h"
#include "../services/Bambu.h"
#include "AgendaDays.h"
#include "Dashboard.h"
#include "FlightText.h"
#include "DataColumns.h"
#include "WeatherLayout.h"
#include "../services/ServiceParsers.h"
#include "MonthView.h"
#include "Personal.h"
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

namespace {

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
  if (flight && liveFlight.valid && ev.start == liveFlight.calStart && y + item->RowHeight <= item->PosY + item->Height) {
    y += item->RowHeight;
    char status[96];
    flighttext::liveStatus(liveFlight, ui_lang, status, sizeof(status));
    drawText(x, y, status);
  }
  return y + item->RowHeight;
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

void loadDefaultLayout() { loadLayout(); }  // the configured template or boxes (Registry.cpp)

int findLayoutIndexByID(int id) {
  for (int i = 0; i < layoutCount; i++)
    if (layout[i].ID == id) return i;
  return -1;
}

LayoutItem* getLayout(uint16_t id) {
  int i = findLayoutIndexByID(id);
  return i >= 0 ? &layout[i] : nullptr;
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
    y += item->RowHeight;
    firstLine = false;
  }

  // The days of the entries, plus today / tomorrow when they are public holidays (AgendaDays.h);
  // such a day starts with "★ Heilige Drei Könige". Day numbers, not "+24 h" (DST).
  auto dayKey = [](time_t at) {
    struct tm lt;
    localtime_r(&at, &lt);
    return personal::dayNumber(personal::Date{lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday});
  };
  const bool clockSet = now > 1700000000;  // before NTP: no holidays (no "Neujahr" in 1970)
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
    struct tm t = {};
    t.tm_year = dy - 1900;
    t.tm_mon = dm - 1;
    t.tm_mday = dd;
    t.tm_wday = (civil::weekdayMonday0(days[d].key) + 1) % 7;  // tm: 0 = Sunday
    char header[40];
    i18n::formatDayHeader(t, ui_lang, header, sizeof(header));
    drawText(item->PosX, y, header);
    y += item->RowHeight + 5;
    holidays::Holiday h;
    if (days[d].holiday && y <= bottom && holidayOf(days[d].key, &h)) {
      drawHolidayStar(item->PosX, y - 10);
      drawText(item->PosX + 14, y, tr(h.name));
      y += item->RowHeight;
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
  int y = item->PosY + item->RowHeight;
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
    y += item->RowHeight;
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
  int days = layouts::weatherDaysFor(item->Width, item->ColWidth);  // one per ColWidth
  if (days > weather.count) days = weather.count;
  char buf[32];
  for (int i = 0; i < days; i++) {
    const WeatherDay& w = weather.day[i];
    const int x = item->PosX + i * item->ColWidth, cx = x + 40;
    if (dayLabels && now > 1700000000) {  // "Fr" / "Fri"; the first day is today
      struct tm d;
      localtime_r(&now, &d);
      d.tm_mday += i;
      d.tm_hour = 12;
      d.tm_isdst = -1;
      mktime(&d);
      drawSparseStringCentered(&epaperFont, cx, y - 73, i18n::weekdayShort(d.tm_wday, ui_lang), GxEPD_BLACK);
    }
    drawSparseChar(&MDI_80_Sparse, x, y, w.icon, GxEPD_BLACK);
    snprintf(buf, sizeof(buf), "%.0f° / %.0f°", w.temp_max, w.temp_min);
    drawSparseStringCentered(&epaperFont, cx, y + 30, buf, GxEPD_BLACK);
  }
}

namespace {

// A temperature in the clock digits ("5°", "-3°"): the digits have no minus or degree sign, drawn here.
// Returns the x after it.
int drawBigTemp(const SparseGFXfont* font, int x, int baseline, float value, int size) {
  const int v = (int)lroundf(value);
  if (v < 0) {
    canvas().fillRect(x, baseline - size * 45 / 100, size * 30 / 100, size / 10 + 1, GxEPD_BLACK);
    x += size * 38 / 100;
  }
  char num[8];
  snprintf(num, sizeof(num), "%d", v < 0 ? -v : v);
  drawSparseString(font, x, baseline, num, GxEPD_BLACK);
  x += getSparseStringWidth(font, num) + size / 14;
  const int r = size / 9 + 2;
  for (int k = 0; k < size / 22 + 2; k++) canvas().drawCircle(x + r, baseline - size + r + 2, r - k, GxEPD_BLACK);
  return x + 2 * r + 4;
}

// "heute" min / max with the arrows' meaning in words: "5° / 2°".
void minMax(const WeatherDay& d, char* out, size_t cap) { snprintf(out, cap, "%.0f° / %.0f°", d.temp_max, d.temp_min); }

// The weather now in area a: icon, temperature, condition, today's max / min (and in larger areas the
// feeling, the rain chance).
void drawWeatherNow(const LayoutItem* item, const wxlayout::Area& a, bool big, bool withDetails) {
  const int x = item->PosX + a.x, y = item->PosY + a.y;
  const WeatherNow& n = weather.now;
  const WeatherDay& today = weather.day[0];
  const uint32_t icon = n.valid ? n.icon : today.icon;
  const float temp = n.valid ? n.temp : today.temp_max;
  char buf[48];
  if (big) {  // the whole-screen view: large icon area, 110 px digits
    drawSparseChar(&MDI_80_Sparse, x + 10, y + 120, icon, GxEPD_BLACK);
    drawBigTemp(&ClockDigits_110, x + 110, y + 125, temp, 110);
    drawSparseString(&Heading_22, x + 12, y + 180, tr(svc::weatherText(n.valid ? n.code : today.weather_code)), GxEPD_BLACK);
    minMax(today, buf, sizeof(buf));
    char line[80];
    snprintf(line, sizeof(line), "%s  %s", tr(i18n::S::WxToday), buf);
    drawSparseString(&epaperFont, x + 12, y + 222, line, GxEPD_BLACK);
    if (weather.count > 1) {
      minMax(weather.day[1], buf, sizeof(buf));
      snprintf(line, sizeof(line), "%s  %s", tr(i18n::S::WxTomorrow), buf);
      drawSparseString(&epaperFont, x + 12, y + 248, line, GxEPD_BLACK);
    }
    return;
  }
  drawSparseChar(&MDI_80_Sparse, x, y + 88, icon, GxEPD_BLACK);
  const int tx = drawBigTemp(&ClockDigits_64, x + 88, y + 80, temp, 64);
  if (!withDetails && a.w - (tx - x) >= 120 && n.valid) {  // room right of the temperature: the feeling
    snprintf(buf, sizeof(buf), "%s %.0f°", tr(i18n::S::WxFeels), n.feels);
    drawSparseString(&epaperFont, tx + 4, y + 52, buf, GxEPD_BLACK);
    if (today.rainChance >= 0) {
      snprintf(buf, sizeof(buf), "%d %%", today.rainChance);
      drawSparseChar(&MDI_22_Sparse, tx + 4, y + 80, MDI_UMBRELLA, GxEPD_BLACK);
      drawSparseString(&epaperFont, tx + 30, y + 78, buf, GxEPD_BLACK);
    }
  }
  drawFittedString(x + 4, y + 114, a.w - 8, tr(svc::weatherText(n.valid ? n.code : today.weather_code)), GxEPD_BLACK);
  minMax(today, buf, sizeof(buf));
  drawSparseString(&epaperFont, x + 4, y + 138, buf, GxEPD_BLACK);
}

// The details as icon, value and label, in columns, by importance; as many as fit.
void drawWeatherDetails(const LayoutItem* item, const wxlayout::Geometry& g) {
  const WeatherNow& n = weather.now;
  const WeatherDay& d = weather.day[0];
  struct Item {
    uint32_t icon;
    char value[20];
    i18n::S label;
  } items[9];
  int count = 0;
  auto add = [&](uint32_t icon, i18n::S label, const char* fmt, auto v) {
    if (count >= 9) return;
    items[count].icon = icon;
    items[count].label = label;
    snprintf(items[count].value, sizeof(items[count].value), fmt, v);
    count++;
  };
  if (n.valid) {
    add(MDI_THERMOMETER, i18n::S::WxFeels, "%.0f°", n.feels);
    add(MDI_HUMIDITY, i18n::S::WxHumidity, "%d %%", (int)n.humidity);
  }
  if (d.rainChance >= 0) add(MDI_UMBRELLA, i18n::S::WxRainChance, "%d %%", (int)d.rainChance);
  if (n.valid) {
    char wind[20];
    snprintf(wind, sizeof(wind), "%.0f %s", n.wind, wxlayout::compass(n.windDir, ui_lang == i18n::Lang::De));
    add(MDI_WIND, i18n::S::WxWind, "%s", wind);
  }
  add(MDI_UV, i18n::S::WxUv, "%.0f", d.uv);
  if (n.valid) add(MDI_WATER, i18n::S::WxDew, "%.0f°", n.dew);
  char hm[8];
  if (d.sunrise >= 0) {
    snprintf(hm, sizeof(hm), "%02d:%02d", d.sunrise / 60, d.sunrise % 60);
    add(MDI_SUNRISE, i18n::S::WxSunrise, "%s", hm);
  }
  if (d.sunset >= 0) {
    snprintf(hm, sizeof(hm), "%02d:%02d", d.sunset / 60, d.sunset % 60);
    add(MDI_SUNSET, i18n::S::WxSunset, "%s", hm);
  }
  if (n.valid) add(MDI_CLOUDY, i18n::S::WxCloud, "%d %%", (int)n.cloud);
  const int cap = wxlayout::detailCapacity(g), colW = g.details.w / g.detailCols;
  for (int i = 0; i < count && i < cap; i++) {
    const int col = i % g.detailCols, row = i / g.detailCols;
    const int x = item->PosX + g.details.x + col * colW, y = item->PosY + g.details.y + row * wxlayout::DETAIL_ROW;
    drawSparseChar(&MDI_22_Sparse, x, y + 26, items[i].icon, GxEPD_BLACK);
    drawSparseString(&Heading_22, x + 28, y + 22, items[i].value, GxEPD_BLACK);
    drawSparseString(&epaperFont, x + 28, y + 40, tr(items[i].label), GxEPD_BLACK);
  }
}

// The forecast days across area a: weekday, icon, max / min (the rain chance where there is room).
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
    if (now > 1700000000) {
      struct tm d;
      localtime_r(&now, &d);
      d.tm_mday += i;
      d.tm_hour = 12;
      d.tm_isdst = -1;
      mktime(&d);
      drawSparseStringCentered(&epaperFont, cx, top + 18, i ? i18n::weekdayShort(d.tm_wday, ui_lang) : tr(i18n::S::WxToday), GxEPD_BLACK);
    }
    drawSparseChar(&MDI_80_Sparse, cx - 40, top + 104, w.icon, GxEPD_BLACK);
    snprintf(buf, sizeof(buf), "%.0f° / %.0f°", w.temp_max, w.temp_min);
    drawSparseStringCentered(&epaperFont, cx, top + 128, buf, GxEPD_BLACK);
    if (g.days.h >= 150 && w.rainChance > 0) {
      snprintf(buf, sizeof(buf), "%d %%", w.rainChance);
      drawSparseStringCentered(&epaperFont, cx, top + 147, buf, GxEPD_BLACK);
    }
  }
}

}  // namespace

// The weather box (stage 8, C8): a design per size (WeatherLayout.h); Classic keeps its row of days.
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
    drawWeatherNow(item, g.now, g.bigDigits, g.details.h > 0);
    if (g.details.h) drawWeatherDetails(item, g);
    if (g.days.h) drawWeatherDays(item, g);
  }
  drawStaleMark(item, Service::Weather, true);
}

// ---- Parcels ----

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
    y += item->RowHeight;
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
    int x = item->PosX + (i % 2) * (half + 4), y = item->PosY + 19 + (i / 2) * item->RowHeight;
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

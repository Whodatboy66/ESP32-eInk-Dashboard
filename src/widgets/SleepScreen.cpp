// The sleep screen (stage 8 part C): original artwork from simple shapes (no bitmap in flash): a
// crescent moon with a closed eye, "z z Z" and a few stars; below it the wake-up time and tomorrow.
#include "SleepScreen.h"
#include "../core/RealTime.h"

#include <time.h>

#include "../../app.h"
#include "../core/Holidays.h"
#include "../i18n/Dates.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "TextFit.h"
#include "Widgets.h"
#include "WeatherLayout.h"

namespace {

// A "Z" of size s with strokes t px thick, top-left at (x, y).
void drawZ(int x, int y, int s, int t) {
  for (int i = 0; i < t; i++) {
    canvas().drawFastHLine(x, y + i, s, GxEPD_BLACK);
    canvas().drawFastHLine(x, y + s - 1 - i, s, GxEPD_BLACK);
    canvas().drawLine(x + s - 1 - i, y + t, x + i, y + s - 1 - t, GxEPD_BLACK);
    canvas().drawLine(x + s - 1, y + t + i, x, y + s - 1 - t + i - t, GxEPD_BLACK);
  }
}

void drawStar(int x, int y, int r) {
  canvas().drawFastHLine(x - r, y, 2 * r + 1, GxEPD_BLACK);
  canvas().drawFastVLine(x, y - r, 2 * r + 1, GxEPD_BLACK);
  canvas().drawLine(x - r / 2, y - r / 2, x + r / 2, y + r / 2, GxEPD_BLACK);
  canvas().drawLine(x - r / 2, y + r / 2, x + r / 2, y - r / 2, GxEPD_BLACK);
}

// The moon: a black disc with a white one cut out, and a closed eye (a white arc).
void drawMoon(int cx, int cy) {
  canvas().fillCircle(cx, cy, 70, GxEPD_BLACK);
  canvas().fillCircle(cx + 38, cy - 22, 62, GxEPD_WHITE);
  for (int w = 0; w < 3; w++)  // the closed eye: a lower half-circle
    for (int a = 200; a <= 340; a += 2) {
      const float r = (a * 3.14159f) / 180.0f;
      canvas().drawPixel(cx - 34 + (int)(12 * cosf(r)), cy + 4 - (int)((10 - w) * sinf(r)), GxEPD_WHITE);
    }
}

// "Morgen: 9:00 Zahnarzt · 12° / 5° · Heilige Drei Könige" from what the store has; "" for nothing.
void tomorrowLine(char* out, size_t cap) {
  out[0] = '\0';
  const time_t now = time(nullptr);
  if (now < REAL_TIME) return;
  struct tm t;
  time_t next = now + 86400;
  localtime_r(&next, &t);
  char parts[3][96] = {"", "", ""};
  for (int i = 0; i < cal.eventCount; i++) {  // the first appointment tomorrow
    struct tm s;
    localtime_r(&cal.next24hEvents[i].start, &s);
    if (s.tm_yday != t.tm_yday || s.tm_year != t.tm_year) continue;
    if (cal.next24hEvents[i].allDay) snprintf(parts[0], sizeof(parts[0]), "%s", cal.next24hEvents[i].title);
    else snprintf(parts[0], sizeof(parts[0]), "%d:%02d %s", s.tm_hour, s.tm_min, cal.next24hEvents[i].title);
    break;
  }
  if (weather.count > 1) wxlayout::maxMinText(weather.day[1].temp_max, weather.day[1].temp_min, parts[1], sizeof(parts[1]));
  holidays::Holiday h;
  if (holidays_on && holidays::holidayOn(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, holidays::parseState(holiday_state), &h))
    snprintf(parts[2], sizeof(parts[2]), "%s", tr(h.name));
  int n = snprintf(out, cap, "%s:", tr(i18n::S::SleepTomorrow));
  bool any = false;
  for (const char* p : parts) {
    if (!p[0] || n >= (int)cap) continue;
    n += snprintf(out + n, cap - n, "%s%s", any ? "  \xC2\xB7  " : " ", p);
    any = true;
  }
  if (!any) out[0] = '\0';
}

}  // namespace

void drawSleepScreen(int untilMinute) {
  const int cx = 400;
  drawMoon(cx - 30, 170);
  drawZ(cx + 70, 140, 18, 3);
  drawZ(cx + 100, 105, 26, 4);
  drawZ(cx + 140, 60, 36, 5);
  drawStar(cx - 170, 80, 7);
  drawStar(cx - 130, 230, 5);
  drawStar(cx + 170, 200, 6);
  drawStar(cx + 60, 60, 4);
  char line[48];
  if (untilMinute >= 0) {
    char hm[8];
    snprintf(hm, sizeof(hm), "%02d:%02d", (untilMinute / 60) % 24, untilMinute % 60);
    snprintf(line, sizeof(line), tr(i18n::S::SleepUntil), hm);
  } else {
    snprintf(line, sizeof(line), "%s", tr(i18n::S::SleepPlain));
  }
  drawSparseStringCentered(&Heading_22, cx, 320, line, GxEPD_BLACK);
  char tomorrow[200];
  tomorrowLine(tomorrow, sizeof(tomorrow));
  if (tomorrow[0]) {
    const int w = getSparseStringWidth(&epaperFont, tomorrow);
    if (w <= 760) drawSparseStringCentered(&epaperFont, cx, 365, tomorrow, GxEPD_BLACK);
    else drawFittedString(20, 365, 760, tomorrow, GxEPD_BLACK);
  }
}

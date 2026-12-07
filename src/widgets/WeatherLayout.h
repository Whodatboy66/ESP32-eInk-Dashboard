#pragma once
// The weather box (stage 8, builds 90-91): a design per box size, like the printer box. Mini: now
// (icon, temperature, condition, min / max). Row (one row high): now on the left, the days across the
// rest. Panel (two rows): now, its details (feels like, humidity, dew point, wind, UV, rain, sunrise,
// sunset), the days below when wide. Full (three rows, arranged like TRMNL's weather since build 91):
// a large now with sunrise, sunset and wind, a side column of large values, today and tomorrow as rows.
// Plain C++, tested on the PC (tests/host/test_weather_layout.cpp); Widgets.cpp draws into it.

#include <cstdio>
#include <cstring>

namespace wxlayout {

// The wind's direction (degrees it comes from) as a compass word: N, NO / NE, O / E, ...
inline const char* compass(int deg, bool german) {
  static const char* const DE[8] = {"N", "NO", "O", "SO", "S", "SW", "W", "NW"};
  static const char* const EN[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const int i = (((deg % 360) + 360) % 360 + 22) / 45 % 8;
  return german ? DE[i] : EN[i];
}

enum class Design : unsigned char { Mini, Row, Panel, Full };

struct Area {
  int x = 0, y = 0, w = 0, h = 0;  // relative to the box; h == 0: not shown
};

struct Geometry {
  Design design = Design::Mini;
  Area now;      // icon, temperature, condition (Full / wide Panel: also sunrise, sunset, wind)
  Area side;     // Full: feels like, humidity, dew point, the condition now (large values)
  Area details;  // the details grid (icon, value, label)
  Area days;     // Row: the days from tomorrow
  Area outlook;  // today and tomorrow as rows: condition, UV, rain, min / max
  int detailCols = 0, dayCount = 0;
  int firstDay = 0;          // Row: 1 (today is the now block on the left)
  bool bigDigits = false;    // the temperature in the 110 px digits
  bool hugeDigits = false;   // ... in the 180 px digits (Full)
};

constexpr int ROW = 150;         // one grid row
constexpr int DAY_W = 96;        // a forecast day: its 80 px icon, weekday and min / max
constexpr int DETAIL_ROW = 44;   // a detail: value line and its label
constexpr int ROW_NOW_W = 260;   // Row: the now block in a wide box (180 in a half one)
constexpr int MAX_DAYS = 7;
constexpr int FULL_TOP = 290;    // Full: the now part, then today / tomorrow

inline int daysIn(int w) {
  const int n = w / DAY_W;
  return n > MAX_DAYS ? MAX_DAYS : n;
}

// "5°", "-3°", "0°" (never "-0°").
inline void tempText(float c, char* out, unsigned cap) {
  int v = (int)(c < 0 ? c - 0.5f : c + 0.5f);
  std::snprintf(out, cap, "%d\xC2\xB0", v);
}

// "13° / 7°" for Classic's row of days and the sleep screen: %.0f's rounding as before, but never
// "-0°" (stage 10: a temperature just below zero printed "-0°" there).
inline void maxMinText(float max, float min, char* out, unsigned cap) {
  char a[12], b[12];
  std::snprintf(a, sizeof(a), "%.0f", max);
  std::snprintf(b, sizeof(b), "%.0f", min);
  std::snprintf(out, cap, "%s\xC2\xB0 / %s\xC2\xB0", std::strcmp(a, "-0") ? a : "0", std::strcmp(b, "-0") ? b : "0");
}

inline Geometry layoutFor(int w, int h) {
  Geometry g;
  if (h < 280) {
    if (w < 380) {
      g.design = Design::Mini;
      g.now = Area{0, 0, w, h};
      return g;
    }
    g.design = Design::Row;
    const int nowW = w >= 600 ? ROW_NOW_W : 180;
    g.now = Area{0, 0, nowW, h};
    g.dayCount = daysIn(w - nowW);
    g.days = Area{nowW, 0, w - nowW, h};
    g.firstDay = 1;
    return g;
  }
  g.detailCols = 2;
  if (w >= 600 && h >= 420) {  // TRMNL's arrangement
    g.design = Design::Full;
    g.hugeDigits = true;
    g.now = Area{0, 0, w * 2 / 3, FULL_TOP};
    g.side = Area{w * 2 / 3, 0, w - w * 2 / 3, FULL_TOP};
    g.outlook = Area{0, FULL_TOP, w, h - FULL_TOP};
    return g;
  }
  g.design = h >= 420 ? Design::Full : Design::Panel;
  if (w >= 600) {  // 4 x 2: now on the left, details and today / tomorrow on the right
    g.design = Design::Panel;
    g.bigDigits = true;
    g.now = Area{0, 0, w / 2, h};
    g.details = Area{w / 2, 0, w - w / 2, ROW};
    g.outlook = Area{w / 2, ROW, w - w / 2, h - ROW};
    return g;
  }
  g.now = Area{0, 0, w, ROW};
  if (h >= 420) {  // 2 x 3: now, details, today / tomorrow
    g.details = Area{0, ROW, w, ROW};
    g.outlook = Area{0, 2 * ROW, w, h - 2 * ROW};
  } else {
    g.outlook = Area{0, ROW, w, h - ROW};
  }
  return g;
}

inline int detailCapacity(const Geometry& g) { return g.details.h ? (g.details.h / DETAIL_ROW) * g.detailCols : 0; }

}  // namespace wxlayout

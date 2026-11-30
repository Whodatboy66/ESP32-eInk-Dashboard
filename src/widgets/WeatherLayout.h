#pragma once
// The weather box (stage 8, C8): a design per box size, like the printer box. Mini: now (icon,
// temperature, condition, min / max). Row (one row high): now on the left, the days across the rest.
// Panel (two rows): now, its details (feels like, humidity, dew point, wind, UV, rain, sunrise,
// sunset), the days below when wide. Full (three rows): a large now, the details, the days.
// Plain C++, tested on the PC (tests/host/test_weather_layout.cpp); Widgets.cpp draws into it.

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
  Area now, details, days;
  int detailCols = 0, dayCount = 0;
  int firstDay = 0;  // Row: 1 (today is the now block on the left)
  bool bigDigits = false;  // the temperature in the 110 px clock digits (else 64 px)
};

constexpr int ROW = 150;         // one grid row
constexpr int DAY_W = 96;        // a forecast day: its 80 px icon, weekday and min / max
constexpr int DETAIL_ROW = 44;   // a detail: value line and its label
constexpr int ROW_NOW_W = 260;   // Row: the now block in a wide box (180 in a half one)
constexpr int MAX_DAYS = 7;

inline int daysIn(int w) {
  const int n = w / DAY_W;
  return n > MAX_DAYS ? MAX_DAYS : n;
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
  const bool full = h >= 420;
  g.design = full ? Design::Full : Design::Panel;
  g.detailCols = 2;
  if (w >= 600) {
    const int topH = full ? 2 * ROW : ROW;
    g.bigDigits = full;
    g.now = Area{0, 0, w / 2, topH};
    g.details = Area{w / 2, 0, w - w / 2, topH};
    g.dayCount = daysIn(w);
    g.days = Area{0, topH, w, h - topH};
    return g;
  }
  g.now = Area{0, 0, w, ROW};
  if (full) {
    g.details = Area{0, ROW, w, ROW};
    g.dayCount = daysIn(w);
    g.days = Area{0, 2 * ROW, w, h - 2 * ROW};
  } else {
    g.details = Area{0, ROW, w, h - ROW};
  }
  return g;
}

inline int detailCapacity(const Geometry& g) { return g.details.h ? (g.details.h / DETAIL_ROW) * g.detailCols : 0; }

}  // namespace wxlayout

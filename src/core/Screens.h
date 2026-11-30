#pragma once
// Several screens (stage 8 part C, docs/plans/STAGE8_DATA_AND_SCREENS.md task C1): which of up to
// four screens is shown now, by time window or by a tap (it stays until the next tap or the next
// window change), and the screen dots in the status bar.
// Plain C++, tested on the PC (tests/host/test_screens.cpp).
#include <cstdint>
#include <cstdio>
#include <ctime>

namespace screens {

constexpr int MAX_SCREENS = 4;

struct Window {
  int16_t from = 0, to = 0;  // minutes of the day; from == to: no window
};

inline bool inWindow(const Window& w, int minuteOfDay) {
  if (w.from == w.to || minuteOfDay < 0) return false;
  if (w.from < w.to) return minuteOfDay >= w.from && minuteOfDay < w.to;
  return minuteOfDay >= w.from || minuteOfDay < w.to;  // past midnight
}

// The screen the clock asks for: the first whose window contains the time, else the first screen.
inline int scheduledScreen(int count, const Window* w, int minuteOfDay) {
  if (count > MAX_SCREENS) count = MAX_SCREENS;
  for (int i = 0; i < count; i++)
    if (inWindow(w[i], minuteOfDay)) return i;
  return 0;
}

// The screen now (0 .. count-1): a tapped one stays until the schedule changes (a window starts or
// ends: tapScheduled is the scheduled screen at the tap), else the scheduled one (build 90).
inline int chooseScreen(int count, const Window* w, int minuteOfDay, int tapIndex, int tapScheduled) {
  if (count < 1) return 0;
  if (count > MAX_SCREENS) count = MAX_SCREENS;
  const int scheduled = scheduledScreen(count, w, minuteOfDay);
  if (tapIndex >= 0 && tapIndex < count && scheduled == tapScheduled) return tapIndex;
  return scheduled;
}

inline int nextScreen(int shown, int count) { return count < 2 || shown + 1 >= count ? 0 : shown + 1; }

// Two windows share a minute (the app refuses that).
inline bool windowsOverlap(const Window* w, int count) {
  for (int i = 0; i < count; i++)
    for (int j = i + 1; j < count; j++) {
      if (w[i].from == w[i].to || w[j].from == w[j].to) continue;
      if (inWindow(w[i], w[j].from) || inWindow(w[j], w[i].from)) return true;
    }
  return false;
}

// "06:00-09:30" <-> a window; "" = none.
inline bool parseWindow(const char* s, Window& out) {
  out = Window();
  if (!s || !s[0]) return true;
  int h1, m1, h2, m2;
  char tail;
  if (std::sscanf(s, "%d:%d-%d:%d%c", &h1, &m1, &h2, &m2, &tail) != 4) return false;
  if (h1 < 0 || h1 > 23 || m1 < 0 || m1 > 59 || h2 < 0 || h2 > 23 || m2 < 0 || m2 > 59) return false;
  out.from = static_cast<int16_t>(h1 * 60 + m1);
  out.to = static_cast<int16_t>(h2 * 60 + m2);
  return true;
}
inline void formatWindow(const Window& w, char* out, size_t cap) {
  if (w.from == w.to) {
    if (cap) out[0] = '\0';
    return;
  }
  std::snprintf(out, cap, "%02d:%02d-%02d:%02d", w.from / 60, w.from % 60, w.to / 60, w.to % 60);
}

// The stored windows ("a;b;c;d", one per screen): a bad or missing part is no window.
inline void parseWindows(const char* s, Window* out) {
  for (int i = 0; i < MAX_SCREENS; i++) out[i] = Window();
  for (int i = 0; s && *s && i < MAX_SCREENS; i++) {
    char part[16];
    int n = 0;
    while (*s && *s != ';' && n < 15) part[n++] = *s++;
    part[n] = '\0';
    while (*s && *s != ';') s++;
    if (*s == ';') s++;
    if (!parseWindow(part, out[i])) out[i] = Window();
  }
}

constexpr int DOT = 8, DOT_GAP = 5;
inline int dotsWidth(int count) { return count < 2 ? 0 : count * DOT + (count - 1) * DOT_GAP; }

}  // namespace screens

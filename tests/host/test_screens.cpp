// Host test for src/core/Screens.h (stage 8 part C): which of up to four screens is shown now (time
// windows, a tap), and the dots in the status bar. Run: tests/host/run.sh
#include <cstring>

#include "src/core/Screens.h"
#include "tests/host/check.h"

namespace {

using namespace screens;
const time_t NOW = 1795000000;

// Screen 0 has no window; 1: 06:00-09:00; 2: 22:00-06:00 (past midnight).
const Window W[MAX_SCREENS] = {{0, 0}, {6 * 60, 9 * 60}, {22 * 60, 6 * 60}, {0, 0}};

void test_screen_choice_edges() {
  CHECK_EQ(scheduledScreen(3, W, 7 * 60), 1);
  CHECK_EQ(scheduledScreen(3, W, 23 * 60 + 30), 2);
  CHECK_EQ(scheduledScreen(3, W, 5 * 60 + 59), 2);
  CHECK_EQ(scheduledScreen(3, W, 6 * 60), 1);   // 06:00 belongs to the window that starts
  CHECK_EQ(scheduledScreen(3, W, 12 * 60), 0);  // outside all windows: the first screen
  CHECK_EQ(scheduledScreen(3, W, -1), 0);       // no clock yet
  // Build 90 (owner): a tapped screen stays until the next tap or until the schedule changes.
  CHECK_EQ(chooseScreen(3, W, 12 * 60, 2, 0), 2);   // tapped at noon (scheduled 0), still noon
  CHECK_EQ(chooseScreen(3, W, 21 * 60, 2, 0), 2);   // hours later, still the same schedule
  CHECK_EQ(chooseScreen(3, W, 22 * 60, 1, 0), 2);   // the night window starts: the tap is over
  CHECK_EQ(chooseScreen(3, W, 12 * 60, -1, 0), 0);  // no tap
  // Fewer screens than the one tapped or scheduled (the owner deleted screen 3): a valid one.
  CHECK_EQ(chooseScreen(2, W, 12 * 60, 3, 0), 0);
  CHECK_EQ(chooseScreen(2, W, 23 * 60, -1, 0), 0);  // screen 2's window no longer counts
  CHECK_EQ(chooseScreen(1, W, 7 * 60, -1, 0), 0);
}

void test_next_and_overlap() {
  CHECK_EQ(nextScreen(0, 3), 1);
  CHECK_EQ(nextScreen(2, 3), 0);
  CHECK_EQ(nextScreen(5, 2), 0);
  const Window a[2] = {{6 * 60, 9 * 60}, {8 * 60, 10 * 60}};
  CHECK(windowsOverlap(a, 2));
  const Window b[2] = {{6 * 60, 9 * 60}, {9 * 60, 10 * 60}};  // touching
  CHECK(!windowsOverlap(b, 2));
  const Window c[2] = {{22 * 60, 6 * 60}, {5 * 60, 7 * 60}};  // past midnight
  CHECK(windowsOverlap(c, 2));
  CHECK(!windowsOverlap(W, 3));
}

void test_parse_and_format() {
  Window w;
  CHECK(parseWindow("06:00-09:30", w) && w.from == 360 && w.to == 570);
  CHECK(parseWindow("", w) && w.from == 0 && w.to == 0);  // none
  CHECK(!parseWindow("25:00-09:00", w));
  char b[16];
  formatWindow(Window{1320, 360}, b, sizeof(b));
  CHECK_STR(b, "22:00-06:00");
  formatWindow(Window{0, 0}, b, sizeof(b));
  CHECK_STR(b, "");
  // The stored list: one window per screen, ';'-separated; a bad or missing part = no window.
  Window ws[MAX_SCREENS];
  parseWindows(";06:00-09:00;x;22:00-06:00", ws);
  CHECK(ws[0].from == ws[0].to && ws[1].from == 360 && ws[2].from == ws[2].to && ws[3].from == 1320);
  parseWindows(nullptr, ws);
  CHECK(ws[3].from == ws[3].to);
}

// The dots are drawn as circles (no font glyphs): 8 px each, 5 px apart; none for one screen.
void test_dots() {
  CHECK_EQ(dotsWidth(3), 3 * 8 + 2 * 5);
  CHECK_EQ(dotsWidth(1), 0);
  CHECK_EQ(dotsWidth(0), 0);
}

}  // namespace

int main() {
  test_screen_choice_edges();
  test_next_and_overlap();
  test_parse_and_format();
  test_dots();
  return finish("screens");
}

// Host test for src/core/PowerPlan.h (clock interval, quiet hours, battery saver). Run: tests/host/run.sh
#include "src/core/PowerPlan.h"
#include "tests/host/check.h"

using namespace power;

static void test_quiet_window() {
  CHECK(inQuietWindow(23 * 60, 23 * 60, 6 * 60));      // start: inside
  CHECK(inQuietWindow(2 * 60, 23 * 60, 6 * 60));       // after midnight
  CHECK(!inQuietWindow(6 * 60, 23 * 60, 6 * 60));      // end: outside
  CHECK(!inQuietWindow(12 * 60, 23 * 60, 6 * 60));
  CHECK(inQuietWindow(13 * 60, 12 * 60, 14 * 60));     // not wrapping
  CHECK(!inQuietWindow(14 * 60, 12 * 60, 14 * 60));
  CHECK(!inQuietWindow(5, 300, 300));                  // from == to: off
  CHECK_EQ(minutesUntil(23 * 60, 6 * 60), 7 * 60);
  CHECK_EQ(minutesUntil(5 * 60 + 59, 6 * 60), 1);
  CHECK_EQ(minutesUntil(360, 360), 1440);
}

static void test_modes() {
  Inputs in;
  in.minuteOfDay = 12 * 60;
  in.batteryPct = 70;
  Plan p = decide(in);
  CHECK(p.mode == Mode::Normal);
  CHECK_EQ(p.stepMin, 1);

  in.minuteOfDay = 23 * 60 + 30;  // night
  p = decide(in);
  CHECK(p.mode == Mode::Night);
  in.buttonWake = true;  // a tap at night shows the dashboard
  p = decide(in);
  CHECK(p.mode == Mode::Normal);
  CHECK(p.night);
  in.buttonWake = false;
  in.quietOn = false;  // switched off
  CHECK(decide(in).mode == Mode::Normal);
  in.quietOn = true;
  in.minuteOfDay = -1;  // clock not set: never night
  CHECK(decide(in).mode == Mode::Normal);
}

static void test_saver_hysteresis() {
  Inputs in;
  in.minuteOfDay = 12 * 60;
  in.clockInterval = 1;
  in.batteryPct = 19;
  Plan p = decide(in);
  CHECK(p.saverOn);
  CHECK(p.mode == Mode::Saver);
  CHECK_EQ(p.stepMin, 15);
  in.saverWasOn = true;
  in.batteryPct = 25;  // between 20 and 30: stays on
  CHECK(decide(in).saverOn);
  in.batteryPct = 30;  // back to normal
  CHECK(!decide(in).saverOn);
  in.saverWasOn = false;
  in.batteryPct = 25;  // coming from above: stays off
  CHECK(!decide(in).saverOn);
  in.batteryPct = 10;
  in.usb = true;  // a computer's USB: no saver
  CHECK(!decide(in).saverOn);
  in.usb = false;
  in.batteryPct = -1;  // no battery measured (USB power): no saver
  CHECK(!decide(in).saverOn);
  in.batteryPct = 10;
  in.clockInterval = 30;  // a longer chosen interval stays
  CHECK_EQ(decide(in).stepMin, 30);
}

static void test_critical() {
  Inputs in;
  in.minuteOfDay = 12 * 60;
  in.batteryPct = 4;
  CHECK(decide(in).mode == Mode::Critical);
  in.minuteOfDay = 1 * 60;  // also at night
  CHECK(decide(in).mode == Mode::Critical);
  in.criticalWasOn = true;
  in.batteryPct = 8;  // recovering a little without charging: stays (no flapping around 5 %)
  CHECK(decide(in).mode == Mode::Critical);
  in.batteryPct = 10;  // charged: back
  CHECK(decide(in).mode != Mode::Critical);
  in.criticalWasOn = false;
  in.batteryPct = 4;
  in.usb = true;
  CHECK(decide(in).mode != Mode::Critical);
  in.usb = false;
  in.batteryPct = -1;  // not plausible: never critical
  CHECK(decide(in).mode != Mode::Critical);
}

static void test_aligned_sleep() {
  const time_t t = 1795000000;  // a real date; 1795000000 % 300 == 100 s into a 5-minute block
  CHECK_EQ(t % 300, 100);
  CHECK_EQ(alignedSleepMicros(t, 0, 5, 500), (int64_t)(200 * 1000000LL + 500000));
  CHECK_EQ(alignedSleepMicros(t, 0, 1, 500), (int64_t)((60 - t % 60) * 1000000LL + 500000));
  // Exactly on the boundary: the next one, a whole period later.
  time_t on = t - t % 900;
  CHECK_EQ(alignedSleepMicros(on, 0, 15, 0), (int64_t)900 * 1000000LL);
  CHECK_EQ(alignedSleepMicros(1000, 0, 5, 500), (int64_t)60 * 1000000LL);  // no real time
  // Night: until the end of the window.
  CHECK_EQ(nightSleepMicros(t, 0, 420, 500), (int64_t)(420 * 60 - t % 60) * 1000000LL + 500000);
}

// The sleep at the end of a night wake is counted from the minute the wake ends in: a tap's refresh
// takes 20-30 s and often crosses a minute (device test 2026-11-25: night until 10:20, a tap at
// 10:12:51 finished at 10:13:17 and slept until 10:21:00).
static void test_sleep_after_night_wake() {
  const time_t t = 1795000000 - 1795000000 % 60 + 17;  // hh:mm:17
  const int from = 10 * 60 + 10, to = 10 * 60 + 20;
  // Finished at 10:13:17: until 10:20:00.5 (6 min 43 s), not 10:21.
  CHECK_EQ(sleepAfterNightWake(t, 0, 10 * 60 + 13, from, to, 1, 500), (int64_t)(7 * 60 - 17) * 1000000LL + 500000);
  // Finished after the window ended (10:20:17): the normal clock rhythm, not "a whole day".
  CHECK_EQ(sleepAfterNightWake(t, 0, to, from, to, 1, 500), alignedSleepMicros(t, 0, 1, 500));
  CHECK_EQ(sleepAfterNightWake(t, 0, to, from, to, 5, 500), alignedSleepMicros(t, 0, 5, 500));
  // Past midnight (23:00-06:00), finished at 05:59:17: 43 s.
  CHECK_EQ(sleepAfterNightWake(t, 0, 5 * 60 + 59, 23 * 60, 6 * 60, 1, 500), (int64_t)43 * 1000000LL + 500000);
}

static void test_hm_and_notes() {
  int m;
  CHECK(parseHm("23:00", m) && m == 1380);
  CHECK(parseHm("6:05", m) && m == 365);
  CHECK(!parseHm("24:00", m));
  CHECK(!parseHm("12:60", m));
  CHECK(!parseHm("noon", m));
  char hm[8];
  formatHm(365, hm, sizeof(hm));
  CHECK_STR(hm, "06:05");

  char n[48];
  const i18n::Lang EN = i18n::Lang::En, DE = i18n::Lang::De;
  Plan p;
  p.mode = Mode::Night;
  note(p, 1, 360, n, sizeof(n), EN);
  CHECK_STR(n, "Night until 06:00");
  note(p, 1, 360, n, sizeof(n), DE);
  CHECK_STR(n, "Nacht bis 06:00");
  p = Plan();
  p.mode = Mode::Saver;
  p.saverOn = true;
  p.stepMin = 15;
  note(p, 1, 360, n, sizeof(n), EN);
  CHECK_STR(n, "Battery saver: every 15 min");
  note(p, 1, 360, n, sizeof(n), DE);
  CHECK_STR(n, "Akku-Sparen: alle 15 Min.");
  p = Plan();
  note(p, 5, 360, n, sizeof(n), EN);
  CHECK_STR(n, "Clock every 5 min");
  note(p, 5, 360, n, sizeof(n), DE);
  CHECK_STR(n, "Uhr alle 5 Min.");
  note(p, 1, 360, n, sizeof(n), DE);
  CHECK_STR(n, "");
}

static void test_estimate() {
  double q = quietHours(true, 23 * 60, 6 * 60);
  CHECK(q > 6.99 && q < 7.01);
  CHECK(quietHours(false, 23 * 60, 6 * 60) == 0.0);
  double prev = 0;
  for (int c : CLOCK_CHOICES) {  // a longer interval lasts longer
    double d = estimateDays(c, 0.0, 3000);
    CHECK(d > prev);
    prev = d;
  }
  CHECK(estimateDays(1, 7.0, 3000) > estimateDays(1, 0.0, 3000));  // quiet hours help
  // Twice the capacity: nearly twice as long (the self-discharge grows with the cell, stage 10).
  CHECK(estimateDays(1, 0.0, 6000) > estimateDays(1, 0.0, 3000) * 1.7);
  // Stage 10: fitted to the device's own measurement (DEVICE_TESTS block 8, 2026-12-04: 0.8 % per
  // day ≈ 131 days with every minute, no quiet hours, 3000 mAh).
  double d1 = estimateDays(1, 0.0, 3000);
  CHECK(d1 > 128 && d1 < 134);
  // The LiPo's own self-discharge keeps long intervals believable (no year-long charge).
  const double d30 = estimateDays(30, 0.0, 3000);
  CHECK(d30 > 300 && d30 < 450);
  CHECK(estimateDays(30, 7.0, 3000) < 500);
}

// Build 93: the night shows the sleep screen by default on a device being set up (new or reset); one
// that is already set up keeps what it had (no stored choice there means the old default, off).
void test_sleep_screen_default() {
  CHECK(sleepScreenDefault(false));
  CHECK(!sleepScreenDefault(true));
}

int main() {
  test_sleep_screen_default();
  test_quiet_window();
  test_modes();
  test_saver_hysteresis();
  test_critical();
  test_aligned_sleep();
  test_sleep_after_night_wake();
  test_hm_and_notes();
  test_estimate();
  return finish("power plan");
}

// Host test for src/core/BatteryRate.h (stage 8, task C5): the battery use the device measures from
// its hourly readings (no USB meter). Run: tests/host/run.sh
#include <cmath>
#include <cstdio>
#include <vector>

#include "src/core/BatteryRate.h"
#include "tests/host/check.h"

namespace {

using battrate::Sample;
const long T0 = 1795000000;

std::vector<Sample> discharge(int hours, int mvFrom, int mvTo, int interval = 1) {
  std::vector<Sample> s;
  for (int h = 0; h <= hours; h++) s.push_back(Sample{T0 + h * 3600L, mvFrom + (mvTo - mvFrom) * h / hours, false, interval, -1});
  return s;
}

bool near(float a, float b, float tol) { return std::fabs(a - b) <= tol; }

void test_steady_discharge() {
  auto s = discharge(52, 4050, 3900);  // 90 % -> 66 %: 24 points in 52 h = 11.1 % per day
  battrate::Rate r = battrate::measureRate(s.data(), (int)s.size());
  std::printf("  52 h: %.2f %% per day over %.0f h (%d samples)\n", r.pctPerDay, r.hours, r.samples);
  CHECK(r.valid);
  CHECK(near(r.pctPerDay, 11.1f, 1.5f));
  CHECK(near(r.hours, 52.0f, 0.1f));
  CHECK_EQ(r.interval, 1);
}

void test_breaks() {
  // A charge in the middle (+150 mV): only the part after it counts.
  auto s = discharge(20, 3950, 3850);
  auto after = discharge(30, 4050, 3950);
  for (auto& x : after) x.t += 21 * 3600L;
  s.insert(s.end(), after.begin(), after.end());
  battrate::Rate r = battrate::measureRate(s.data(), (int)s.size());
  CHECK(r.valid && near(r.hours, 30.0f, 0.1f));
  // A USB sample breaks the run: what's after it is too short.
  auto u = discharge(40, 4050, 3950);
  u[30].usb = true;
  CHECK(!battrate::measureRate(u.data(), (int)u.size()).valid);
  // Only 8 h: not yet.
  auto shortRun = discharge(8, 4050, 3950);
  CHECK(!battrate::measureRate(shortRun.data(), (int)shortRun.size()).valid);
  // A gap of 5 h (switched off, reset): breaks.
  auto g = discharge(40, 4050, 3950);
  for (size_t i = 30; i < g.size(); i++) g[i].t += 5 * 3600L;
  CHECK(!battrate::measureRate(g.data(), (int)g.size()).valid);
  // The clock interval changed: breaks (0 = unknown, from older lines: no break).
  auto c = discharge(40, 4050, 3900);
  for (size_t i = 0; i < 20; i++) c[i].interval = 5;
  battrate::Rate rc = battrate::measureRate(c.data(), (int)c.size());
  CHECK(rc.valid && near(rc.hours, 20.0f, 0.1f) && rc.interval == 1);
  auto o = discharge(40, 4050, 3900, 0);
  CHECK(battrate::measureRate(o.data(), (int)o.size()).valid);
  // On the charger without a battery (4.21 V): never a run.
  auto usb = discharge(40, 4210, 4210);
  CHECK(!battrate::measureRate(usb.data(), (int)usb.size()).valid);
}

void test_noise_and_flat() {
  auto s = discharge(48, 4000, 3950);
  for (size_t i = 0; i < s.size(); i++) s[i].mv += (i % 2 ? 10 : -10);
  battrate::Rate r = battrate::measureRate(s.data(), (int)s.size());
  CHECK(r.valid && r.pctPerDay > 0);
  // A drop under 2 points (flat part, short): no claim.
  auto flat = discharge(14, 3820, 3815);
  CHECK(!battrate::measureRate(flat.data(), (int)flat.size()).valid);
}

void test_calibration() {
  battrate::Rate r;
  r.valid = true;
  r.pctPerDay = 5.0f;  // 20 days per charge measured
  CHECK(near((float)battrate::calibration(r, 40.0), 0.5f, 0.01f));
  CHECK(near((float)battrate::calibration(r, 400.0), 0.1f, 0.01f));  // clamped
  // Build 93: the first real measurement (2026-12-04, 0.76 % per day = 131 days) was 6.5 x the
  // model (20 days): the factor goes through, so the clock card shows what Diagnostics shows.
  r.pctPerDay = 100.0f / 131.0f;
  CHECK(near((float)battrate::calibration(r, 20.0), 6.55f, 0.01f));
  CHECK(near((float)battrate::calibration(r, 1.0), 10.0f, 0.01f));  // clamped
  r.valid = false;
  CHECK(near((float)battrate::calibration(r, 40.0), 1.0f, 0.01f));
}

void test_parse_line() {
  Sample s;
  CHECK(battrate::parseLine("1795000000,3987,0,5", s) && s.mv == 3987 && !s.usb && s.interval == 5);
  CHECK(battrate::parseLine("1795000000,3987,1", s) && s.usb && s.interval == 0);  // older lines
  CHECK(!battrate::parseLine("garbage", s));
  // Stage 10: the quiet hours per day (minutes) as a fifth column; older lines: unknown (-1).
  CHECK(battrate::parseLine("1795000000,3987,0,5,420", s) && s.interval == 5 && s.quietMin == 420);
  CHECK(battrate::parseLine("1795000000,3987,0,5", s) && s.quietMin == -1);
}

// Stage 10: a change of the quiet hours ends the stretch (the use differs), as a clock change does;
// the rate carries the stretch's quiet hours for the calibration.
void test_quiet_hours() {
  auto s = discharge(52, 4050, 3900);
  for (size_t i = 0; i < s.size(); i++) s[i].quietMin = i < 20 ? 0 : 420;
  battrate::Rate r = battrate::measureRate(s.data(), (int)s.size());
  CHECK(r.valid && r.quietMin == 420);
  CHECK(r.hours < 33.0f);  // only from the change on
  for (auto& x : s) x.quietMin = -1;  // old lines: no break, unknown
  r = battrate::measureRate(s.data(), (int)s.size());
  CHECK(r.valid && r.quietMin == -1 && r.hours > 51.0f);
}

}  // namespace

int main() {
  test_steady_discharge();
  test_breaks();
  test_noise_and_flat();
  test_calibration();
  test_parse_line();
  test_quiet_hours();
  return finish("battery rate");
}

#pragma once
// Battery use measured by the device itself (stage 8, task C5; moved from stage 10): from the hourly
// readings in /battery.csv ("unix,millivolts,usb,clock interval,quiet minutes"), the newest stretch on battery is
// fitted to a straight line of charge over time. Plain C++, tested on the PC
// (tests/host/test_battery_rate.cpp); the API reads the file (Api.cpp).
#include <cstdio>

#include "../hardware/BatteryCurve.h"

namespace battrate {

struct Sample {
  long t;        // unix time
  int mv;        // battery voltage (Wi-Fi off)
  bool usb;      // USB from a computer seen
  int interval;  // the clock interval then (minutes; 0 = unknown, older lines)
  int quietMin;  // stage 10: the night quiet hours per day then (minutes; -1 = unknown, older lines)
};

struct Rate {
  bool valid = false;
  float pctPerDay = 0;  // charge used per day
  float hours = 0;      // length of the stretch measured
  int samples = 0;
  int interval = 0;     // the clock interval during it (0 = unknown)
  int quietMin = -1;    // the quiet hours per day during it (minutes; -1 = unknown)
};

constexpr long MAX_GAP_S = 3 * 3600;   // longer: switched off or reset in between
constexpr int CHARGE_RISE_MV = 40;     // a rise above this between two readings: charged
constexpr float MIN_HOURS = 12.0f;
constexpr int MIN_SAMPLES = 4;
constexpr float MIN_DROP = 2.0f;       // percentage points over the stretch, or it's noise

inline bool parseLine(const char* line, Sample& s) {
  long t = 0;
  int mv = 0, usb = 0, interval = 0, quiet = -1;
  const int n = std::sscanf(line, "%ld,%d,%d,%d,%d", &t, &mv, &usb, &interval, &quiet);
  if (n < 3) return false;
  s = Sample{t, mv, usb != 0, n >= 4 ? interval : 0, n >= 5 ? quiet : -1};
  return true;
}

// The newest stretch without a break: a USB sample, a reading that isn't a battery at rest (outside
// 3.0-4.165 V), a rise of more than CHARGE_RISE_MV (charging), a gap over MAX_GAP_S, a change of
// the clock interval or of the quiet hours. Valid with at least MIN_HOURS, MIN_SAMPLES and a fitted
// drop of MIN_DROP.
inline Rate measureRate(const Sample* s, int n) {
  Rate r;
  if (n < MIN_SAMPLES) return r;
  auto usable = [](const Sample& x) { return !x.usb && batteryReadingPlausible(x.mv / 1000.0f); };
  int end = n - 1;
  while (end >= 0 && !usable(s[end])) end--;
  if (end < 0) return r;
  int start = end;
  while (start > 0) {
    const Sample& a = s[start - 1];
    const Sample& b = s[start];
    if (!usable(a) || b.t - a.t > MAX_GAP_S || b.t <= a.t || b.mv - a.mv > CHARGE_RISE_MV) break;
    if (a.interval && b.interval && a.interval != b.interval) break;
    if (a.quietMin >= 0 && b.quietMin >= 0 && a.quietMin != b.quietMin) break;
    start--;
  }
  const int count = end - start + 1;
  const float hours = (s[end].t - s[start].t) / 3600.0f;
  if (count < MIN_SAMPLES || hours < MIN_HOURS) return r;
  // Least squares of charge (%) over time (h).
  double sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (int i = start; i <= end; i++) {
    const double x = (s[i].t - s[start].t) / 3600.0, y = batteryPercent(s[i].mv / 1000.0f);
    sx += x;
    sy += y;
    sxx += x * x;
    sxy += x * y;
  }
  const double den = count * sxx - sx * sx;
  if (den <= 0) return r;
  const double slope = (count * sxy - sx * sy) / den;  // % per hour (negative when discharging)
  if (-slope * hours < MIN_DROP) return r;
  r.valid = true;
  r.pctPerDay = static_cast<float>(-slope * 24.0);
  r.hours = hours;
  r.samples = count;
  r.interval = s[end].interval;
  r.quietMin = s[end].quietMin;
  return r;
}

// Measured days per charge against the model's at the same settings: the factor for the estimates
// (clamped 0.1-10 against a broken reading; 1 without a measurement). Build 93: was 0.3-3, but the
// first real measurement was 6.5 x the model.
inline double calibration(const Rate& r, double modelDays) {
  if (!r.valid || r.pctPerDay <= 0 || modelDays <= 0) return 1.0;
  const double f = (100.0 / r.pctPerDay) / modelDays;
  return f < 0.1 ? 0.1 : f > 10.0 ? 10.0 : f;
}

}  // namespace battrate

#pragma once
// The deep-sleep timer and the clock count the same internal oscillator, which can run a few tenths of
// a percent fast or slow: after a night the device wakes minutes early and believes it is on time
// until the internet time corrects it. Each sync measures how far the clock was off since the last one;
// the learned rate (ppm: real seconds per counted second, minus one) lengthens or shortens every sleep
// and corrects the clock after a wake. Plain C++, tested on the PC (tests/host/test_sleep_drift.cpp).
#include <cstdint>

namespace sleepdrift {

constexpr int32_t MAX_PPM = 30000;      // 3 %: beyond that a sync is a clock jump, not drift
constexpr double MIN_ELAPSED_S = 3600;  // shorter stretches since the last sync are too noisy
constexpr int32_t MAX_STEP_PPM = 1500;  // per sync: a wrong time answer moves the rate this much at most

// offsetS: the internet time minus the device's clock at the sync; elapsedS: the device's seconds since
// the last sync. The clock is already corrected with ppm, so the offset is what is still wrong; half of
// it is taken each time, at most MAX_STEP_PPM (a single odd sync can't throw the rate off).
inline int32_t updatePpm(int32_t ppm, double offsetS, double elapsedS) {
  if (elapsedS < MIN_ELAPSED_S) return ppm;
  const double sample = offsetS / elapsedS * 1e6;
  if (sample > MAX_PPM || sample < -MAX_PPM) return ppm;
  double step = sample / 2;
  if (step > MAX_STEP_PPM) step = MAX_STEP_PPM;
  if (step < -MAX_STEP_PPM) step = -MAX_STEP_PPM;
  double next = ppm + step;
  if (next > MAX_PPM) next = MAX_PPM;
  if (next < -MAX_PPM) next = -MAX_PPM;
  return (int32_t)(next < 0 ? next - 0.5 : next + 0.5);
}

// The timer to set for realUs of real time.
inline uint64_t timerUs(uint64_t realUs, int32_t ppm) {
  if (!ppm) return realUs;
  return (uint64_t)((double)realUs / (1.0 + ppm * 1e-6) + 0.5);
}

// After a sleep the clock counted as sleptUs: what to add to it.
inline int64_t correctionUs(int64_t sleptUs, int32_t ppm) { return ppm ? (int64_t)((double)sleptUs * ppm * 1e-6) : 0; }

}  // namespace sleepdrift

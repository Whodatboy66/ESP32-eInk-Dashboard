// Host test for src/core/SleepDrift.h: the deep-sleep timer runs fast or slow; the rate learned from the
// internet time corrects the sleep length and the clock after a wake. Run: tests/host/run.sh
#include <cstdint>
#include <cstdlib>

#include "src/core/SleepDrift.h"
#include "tests/host/check.h"

using namespace sleepdrift;

namespace {

// Measured on a device: 8 hours of sleep, the clock 165 s ahead at the morning sync.
void test_learns_the_rate() {
  int32_t ppm = 0;
  ppm = updatePpm(ppm, -165.0, 8 * 3600.0);  // the clock was 165 s ahead: real time ran slower
  CHECK_EQ(ppm, -MAX_STEP_PPM);               // at most MAX_STEP_PPM per sync: one odd answer can't throw it far
  for (int i = 0; i < 10; i++) {               // the same device again: what is left of the error
    const double residual = 8 * 3600.0 * (-5729 - ppm) / 1e6;
    ppm = updatePpm(ppm, residual, 8 * 3600.0);
  }
  CHECK(std::abs(ppm - (-5729)) < 20);
}

void test_ignores_noise() {
  CHECK_EQ(updatePpm(-1000, -5.0, 600.0), -1000);         // less than an hour since the last sync
  CHECK_EQ(updatePpm(-1000, -3000.0, 8 * 3600.0), -1000);  // more than 3 %: a clock jump, not drift
  CHECK_EQ(updatePpm(MAX_PPM - 1000, 36.0, 3600.0), MAX_PPM);  // +10000 ppm: never beyond the limit
  CHECK_EQ(updatePpm(0, 8 * 3600.0 * 0.02, 8 * 3600.0), MAX_STEP_PPM);  // a wrong time answer (2 %): one step only
}

void test_sleep_and_clock() {
  // A clock 5729 ppm fast: 8 hours of real time need a longer timer, and the clock is put back after.
  const uint64_t real = 8ULL * 3600 * 1000000;
  const uint64_t timer = timerUs(real, -5729);
  CHECK(timer > real && timer - real > 160ULL * 1000000 && timer - real < 170ULL * 1000000);
  const int64_t fix = correctionUs((int64_t)timer, -5729);  // the clock counted "timer"; real time was "real"
  CHECK(std::llabs((int64_t)timer + fix - (int64_t)real) < 1000000);  // within a second
  CHECK_EQ(timerUs(real, 0), real);
  CHECK_EQ(correctionUs(60000000, 0), 0);
}

}  // namespace

int main() {
  test_learns_the_rate();
  test_ignores_noise();
  test_sleep_and_clock();
  return finish("sleep drift");
}

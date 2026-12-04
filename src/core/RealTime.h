#pragma once
// The clock: whether it is set yet, and the local minute of the day (build 92: one place for what
// was written out in about 30). Plain C++, used on the PC too.
#include <ctime>

// Before this time (November 2023) the clock isn't set yet: no internet time since power-up.
constexpr time_t REAL_TIME = 1700000000;

// The local minute of the day (0-1439) at t, or -1 while the clock isn't set.
inline int localMinuteOfDay(time_t t) {
  struct tm lt;
  return (t > REAL_TIME && localtime_r(&t, &lt)) ? lt.tm_hour * 60 + lt.tm_min : -1;
}

#pragma once
// Build 99: the last step before an unplanned restart. A crash in setup mode left nothing in the log
// (the lines of that session were still in memory); each risky step notes itself here, in memory that
// a reset keeps (RTC, not cleared at boot), and the next start logs it with the restart reason.
#include <cstdarg>
#include <cstdint>
#include <cstdio>

namespace crashtrail {

constexpr uint32_t MAGIC = 0xC7A5D00Du;
struct Trail {
  uint32_t magic;
  char step[44];
};

#ifdef RENDER_ON_PC
inline void step(const char*, ...) {}
#else
extern Trail trail;  // App.cpp (RTC_NOINIT_ATTR)
inline void step(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  std::vsnprintf(trail.step, sizeof(trail.step), fmt, ap);
  va_end(ap);
  trail.magic = MAGIC;
}
#endif

}  // namespace crashtrail

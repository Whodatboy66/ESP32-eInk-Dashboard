#pragma once
// The version as people see it: "v1.1", or "v1.1.2" when there is a fix number (FW_VERSION in
// configure.h makes "1.1" / "1.1.2"). Devices set to the beta channel also show the build number
// ("v1.1 · 104"), so test builds can be told apart; the build number orders the updates.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace fwversion {

constexpr const char* BUILD_SEP = " \xC2\xB7 ";  // " · " before the build number

// "1.1 · 104" on beta devices, else "1.1" (the update texts put the "v" in front). A label that
// doesn't fit cap is the plain version: a build number is never shown cut.
inline void versionLabel(const char* version, uint32_t build, bool beta, char* out, size_t cap) {
  if (!cap) return;
  if (beta) {
    char full[40];
    const int n = std::snprintf(full, sizeof(full), "%s%s%u", version, BUILD_SEP, (unsigned)build);
    if (n > 0 && (size_t)n < cap) {
      std::memcpy(out, full, (size_t)n + 1);
      return;
    }
  }
  std::snprintf(out, cap, "%s", version);
}

// The status bar's text: "v" and the label ("v1.1 · 104" / "v1.1"), cut to cap.
inline void shownVersion(const char* version, uint32_t build, bool beta, char* out, size_t cap) {
  if (!cap) return;
  char label[40];
  versionLabel(version, build, beta, label, sizeof(label));
  std::snprintf(out, cap, "v%s", label);
}

// The text without its build number: everything before " · <build>" (the status bar gives the build
// number up first when its notes need the room).
inline void withoutBuild(const char* text, char* out, size_t cap) {
  if (!cap) return;
  const char* sep = std::strstr(text, BUILD_SEP);
  const size_t n = sep ? (size_t)(sep - text) : std::strlen(text);
  std::snprintf(out, cap, "%.*s", (int)n, text);
}

}  // namespace fwversion

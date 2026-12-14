// Host test for src/update/Version.h: the version text the status bar shows ("v1.1", "v1.1.2"; with the
// build number on devices set to the beta channel). Run: tests/host/run.sh
#include <cstring>

#include "src/update/Version.h"
#include "tests/host/check.h"

namespace {

void test_shown_version() {
  char out[32];
  fwversion::shownVersion("0.9", 102, false, out, sizeof(out));
  CHECK_STR(out, "v0.9");
  fwversion::shownVersion("1.1.2", 140, false, out, sizeof(out));
  CHECK_STR(out, "v1.1.2");
  fwversion::shownVersion("0.9", 102, true, out, sizeof(out));
  CHECK_STR(out, "v0.9 \xC2\xB7 102");
  fwversion::shownVersion("1.10", 1234, true, out, sizeof(out));
  CHECK_STR(out, "v1.10 \xC2\xB7 1234");
}

void test_small_buffer() {
  char out[6];
  std::memset(out, 'x', sizeof(out));
  fwversion::shownVersion("1.10.12", 9, true, out, sizeof(out));
  CHECK_EQ(std::strlen(out), 5u);  // cut, NUL-terminated, never past the buffer
  CHECK(std::strncmp(out, "v1.10", 5) == 0);
}

// The label inside the update texts ("Neue Version v%s"): the version, with the build on beta devices;
// a label that doesn't fit is the plain version (never a cut build number).
void test_version_label() {
  char out[16];
  fwversion::versionLabel("0.9", 103, true, out, sizeof(out));
  CHECK_STR(out, "0.9 \xC2\xB7 103");
  fwversion::versionLabel("0.9", 103, false, out, sizeof(out));
  CHECK_STR(out, "0.9");
  fwversion::versionLabel("1.10.12", 99999, true, out, sizeof(out));  // 16 bytes with the build: too long
  CHECK_STR(out, "1.10.12");
}

// The status bar gives the build number up first when its notes need the room.
void test_without_build() {
  char out[24];
  fwversion::withoutBuild("Update verfügbar  v0.9 \xC2\xB7 103", out, sizeof(out));
  CHECK_STR(out, "Update verfügbar  v0.9");
  fwversion::withoutBuild("v1.1", out, sizeof(out));
  CHECK_STR(out, "v1.1");
}

}  // namespace

int main() {
  test_shown_version();
  test_small_buffer();
  test_version_label();
  test_without_build();
  return finish("version");
}

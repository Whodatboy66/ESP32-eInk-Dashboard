// Host test for src/services/PictureRules.h (stage 8 part D): when the picture of the day is loaded,
// and its title and artist. Run: tests/host/run.sh
#include <ArduinoJson.h>

#include "src/services/PictureRules.h"
#include "tests/host/check.h"

namespace {

using namespace picture;
const time_t NOW = 1795000000;

void test_due() {
  // A new day from 06:00 (the Action publishes at about 04:40 German time), never twice the same day.
  CHECK(pictureDue(100, 99, 6 * 60, NOW, 0));
  CHECK(!pictureDue(100, 99, 5 * 60 + 59, NOW, 0));
  CHECK(!pictureDue(100, 100, 12 * 60, NOW, 0));
  CHECK(pictureDue(100, 0, 3 * 60, NOW, 0));          // never loaded (after a reset): at once
  CHECK(!pictureDue(100, 99, 12 * 60, NOW, NOW + 60));  // a failure: wait for the retry
  CHECK(pictureDue(100, 99, 12 * 60, NOW, NOW));
  CHECK(!pictureDue(0, 0, -1, 1000, 0));              // no clock yet
}

void test_meta() {
  Meta m;
  CHECK(parseMeta(R"({"title":"Salome Dancing Before Herod","artist":"Jan Saenredam, 1590/1600","date":"2026-12-04"})", m));
  CHECK_STR(m.title, "Salome Dancing Before Herod");
  CHECK_STR(m.artist, "Jan Saenredam, 1590/1600");
  CHECK_STR(m.date, "2026-12-04");
  CHECK(!parseMeta("not json", m));
  CHECK(parseMeta(R"({"title":"Boot"})", m) && m.artist[0] == '\0');
}

}  // namespace

int main() {
  test_due();
  test_meta();
  return finish("picture");
}

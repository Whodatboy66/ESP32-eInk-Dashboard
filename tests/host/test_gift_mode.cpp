// Host test for src/core/GiftMode.h (stage 9 part B): the greeting, what a start shows, when the gift
// mode ends. Run: tests/host/run.sh
#include "src/core/GiftMode.h"
#include "tests/host/check.h"

using namespace gift;

namespace {

bool noSnowman(uint32_t cp) { return cp != 0x2603; }

void test_greeting() {
  CHECK(validGreeting("", noSnowman));                          // empty: the default greeting
  CHECK(validGreeting("Frohe Weihnachten, Oma!", noSnowman));
  CHECK(validGreeting("äöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöü", noSnowman));   // 60
  CHECK(!validGreeting("äöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüäöüx", noSnowman));  // 61
  CHECK(!validGreeting("Schnee \xE2\x98\x83", noSnowman));
  CHECK(!validGreeting(nullptr, noSnowman));
  CHECK_STR(greetingOr("", i18n::Lang::De), "Willkommen!");
  CHECK_STR(greetingOr("   ", i18n::Lang::En), "Welcome!");
  CHECK_STR(greetingOr("Hallo Oma", i18n::Lang::De), "Hallo Oma");
}

void test_start() {
  CHECK(startScreen(true, false) == Start::Dashboard);
  CHECK(startScreen(true, true) == Start::Dashboard);   // a WLAN saved ends the gift mode anyway
  CHECK(startScreen(false, true) == Start::Welcome);
  CHECK(startScreen(false, false) == Start::Hotspot);
  // The hotspot of a gift sleeps after the timeout (button only); a plain first start keeps it on.
  CHECK(sleepsAfterTimeout(Start::Welcome));
  CHECK(!sleepsAfterTimeout(Start::Hotspot));
}

void test_end() {
  CHECK(!stillPending(true, true));    // the WLAN was saved: done
  CHECK(stillPending(true, false));
  CHECK(!stillPending(false, false));
}

}  // namespace

int main() {
  test_greeting();
  test_start();
  test_end();
  return finish("gift mode");
}

// Host test for src/personal/Countdowns.h: the countdown box's entries (the file and
// the app's save) and their texts. Run: tests/host/run.sh
#include <cstring>

#include "src/personal/Countdowns.h"
#include "tests/host/check.h"

using namespace personal;

namespace {

bool noSnowman(uint32_t cp) { return cp != 0x2603; }
bool noSymbols(uint32_t cp) { return cp < 0x2600; }  // like the screen font: no symbols, no emoji

void test_parse_and_write() {
  const char* json = R"({"countdowns":[{"name":"Urlaub","date":"2026-12-24"},{"name":"  Omas 80. ","date":"2027-03-01"}]})";
  CountdownList l;
  char err[96];
  CHECK(parseCountdowns(json, std::strlen(json), l, err, sizeof(err), noSnowman));
  CHECK_EQ(l.count, 2);
  CHECK_STR(l.items[0].name, "Urlaub");
  CHECK(l.items[0].date.y == 2026 && l.items[0].date.m == 12 && l.items[0].date.d == 24);
  CHECK_STR(l.items[1].name, "Omas 80.");  // trimmed
  char out[512];
  const size_t n = writeCountdowns(l, out, sizeof(out));
  CHECK(n > 0);
  CountdownList back;
  CHECK(parseCountdowns(out, n, back, err, sizeof(err), noSnowman));
  CHECK(back.count == 2 && !std::strcmp(back.items[1].name, "Omas 80.") && back.items[1].date.m == 3);
}

void test_refused() {
  CountdownList l;
  char err[96];
  const char* four = R"({"countdowns":[{"name":"a","date":"2027-01-01"},{"name":"b","date":"2027-01-01"},{"name":"c","date":"2027-01-01"},{"name":"d","date":"2027-01-01"}]})";
  CHECK(!parseCountdowns(four, std::strlen(four), l, err, sizeof(err), noSnowman) && err[0]);
  const char* badDate = R"({"countdowns":[{"name":"Urlaub","date":"2027-02-30"}]})";
  CHECK(!parseCountdowns(badDate, std::strlen(badDate), l, err, sizeof(err), noSnowman) && err[0]);
  const char* noName = R"({"countdowns":[{"name":"   ","date":"2027-02-01"}]})";
  CHECK(!parseCountdowns(noName, std::strlen(noName), l, err, sizeof(err), noSnowman) && err[0]);
  const char* longName = R"({"countdowns":[{"name":"1234567890123456789012345678901","date":"2027-02-01"}]})";
  CHECK(!parseCountdowns(longName, std::strlen(longName), l, err, sizeof(err), noSnowman) && err[0]);
  CHECK(!parseCountdowns("garbage", 7, l, err, sizeof(err), noSnowman) && err[0]);
  // A character the screen can't show is left out (as for tasks), not an error.
  const char* snow = R"({"countdowns":[{"name":"Schnee ☃","date":"2027-02-01"}]})";
  char removed[16] = "x";
  CHECK(parseCountdowns(snow, std::strlen(snow), l, err, sizeof(err), noSnowman, i18n::Lang::En, removed, sizeof(removed)));
  CHECK_STR(l.items[0].name, "Schnee");
  CHECK_STR(removed, "☃");  // reported, as for tasks
  // Each removed character once, never cut: three names with emoji don't overflow the answer.
  const char* many = R"({"countdowns":[{"name":"A ☃","date":"2027-02-01"},{"name":"B 😀😁😂","date":"2027-02-02"},)"
                     R"({"name":"C ☃😃😄😅😆😇😈","date":"2027-02-03"}]})";
  char small[16];
  CHECK(parseCountdowns(many, std::strlen(many), l, err, sizeof(err), noSymbols, i18n::Lang::En, small, sizeof(small)));
  CHECK_STR(small, "☃😀😁😂");  // 3 + 3 x 4 = 15 bytes: the next whole emoji doesn't fit
  const char* plain = R"({"countdowns":[{"name":"Urlaub","date":"2027-02-01"}]})";
  CHECK(parseCountdowns(plain, std::strlen(plain), l, err, sizeof(err), noSnowman, i18n::Lang::En, removed, sizeof(removed)));
  CHECK_STR(removed, "");
}

void test_texts() {
  Countdown c;
  std::snprintf(c.name, sizeof(c.name), "Urlaub");
  c.date = Date{2026, 12, 24};
  char t[64];
  CHECK(countdownText(c, Date{2026, 12, 7}, i18n::Lang::De, t, sizeof(t)));
  CHECK_STR(t, "Noch 17 Tage bis Urlaub");
  CHECK(countdownText(c, Date{2026, 12, 23}, i18n::Lang::De, t, sizeof(t)));
  CHECK_STR(t, "Morgen: Urlaub");
  CHECK(countdownText(c, Date{2026, 12, 24}, i18n::Lang::De, t, sizeof(t)));
  CHECK_STR(t, "Heute: Urlaub!");
  CHECK(!countdownText(c, Date{2026, 12, 25}, i18n::Lang::De, t, sizeof(t)));  // gone the day after
  CHECK(countdownText(c, Date{2026, 12, 7}, i18n::Lang::En, t, sizeof(t)));
  CHECK_STR(t, "17 days until Urlaub");
}

}  // namespace

int main() {
  test_parse_and_write();
  test_refused();
  test_texts();
  return finish("countdowns");
}

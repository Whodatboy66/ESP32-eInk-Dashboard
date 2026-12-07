// Host test for src/services/Waste.h (stage 10 step C): the kind of bin from a pickup's title, the
// abfall.io period in the link, the list of the next pickups, the "Morgen: …" note. Run: tests/host/run.sh
#include <cstring>

#include "src/personal/PersonalText.h"
#include "src/services/Waste.h"
#include "tests/host/check.h"

using namespace waste;

namespace {

long day(int y, int m, int d) { return personal::dayNumber(personal::Date{y, m, d}); }

void test_kinds() {
  CHECK(kindOf("Restmüll") == Kind::Rest);
  CHECK(kindOf("Restabfall 14-tägig") == Kind::Rest);
  CHECK(kindOf("Biotonne") == Kind::Bio);
  CHECK(kindOf("Bioabfall") == Kind::Bio);
  CHECK(kindOf("Altpapier") == Kind::Paper);
  CHECK(kindOf("Blaue Tonne") == Kind::Paper);
  CHECK(kindOf("Papier/Pappe") == Kind::Paper);
  CHECK(kindOf("Gelber Sack") == Kind::Yellow);
  CHECK(kindOf("Gelbe Tonne") == Kind::Yellow);
  CHECK(kindOf("Wertstoffe") == Kind::Yellow);
  CHECK(kindOf("Leichtverpackungen") == Kind::Yellow);
  CHECK(kindOf("Glas") == Kind::Glass);
  CHECK(kindOf("Sperrmüll") == Kind::Other);
  CHECK(kindOf("GELBER SACK") == Kind::Yellow);  // any case
  CHECK(kindOf("") == Kind::Other);
}

void test_period() {
  char out[300];
  const char* url = "https://api.abfall.io/?key=k&mode=export&idhousenumber=1&timeperiod=20260101-20261231&type=ics";
  CHECK(withPeriod(url, 2026, 12, 7, out, sizeof(out)));
  CHECK_STR(out, "https://api.abfall.io/?key=k&mode=export&idhousenumber=1&timeperiod=20261207-20271207&type=ics");
  CHECK(withPeriod(url, 2028, 2, 29, out, sizeof(out)));  // a leap day: a year later is 2029-03-01
  CHECK(std::strstr(out, "timeperiod=20280229-20290301") != nullptr);
  // No period: the link as it is.
  CHECK(!withPeriod("https://example.com/muell.ics", 2026, 12, 7, out, sizeof(out)));
  CHECK_STR(out, "https://example.com/muell.ics");
  // Not 8 + 8 digits: left alone.
  CHECK(!withPeriod("https://x/?timeperiod=2026-2027", 2026, 12, 7, out, sizeof(out)));
  CHECK_STR(out, "https://x/?timeperiod=2026-2027");
}

void test_list() {
  const long today = day(2026, 12, 7);
  List l;
  add(l, day(2026, 12, 9), "Papier", today);
  add(l, day(2026, 12, 8), "Gelber Sack", today);
  add(l, day(2026, 12, 8), "Restmüll", today);
  add(l, day(2026, 12, 8), "Gelber Sack", today);  // the same twice: once
  add(l, day(2026, 12, 6), "Bioabfall", today);    // over: left out
  add(l, day(2026, 12, 20), "Sperrmüll", today);
  CHECK_EQ(l.count, 4);
  CHECK(l.p[0].day == day(2026, 12, 8) && l.p[1].day == day(2026, 12, 8) && l.p[2].day == day(2026, 12, 9));
  CHECK(l.p[3].kind == Kind::Other);
  CHECK_STR(l.p[3].title, "Sperrmüll");
  // At most MAX_PICKUPS: the nearest stay.
  List full;
  for (int i = 0; i < MAX_PICKUPS + 4; i++) add(full, today + 30 - i, "Restmüll", today);
  CHECK_EQ(full.count, MAX_PICKUPS);
  CHECK_EQ(full.p[0].day, today + 30 - (MAX_PICKUPS + 3));
}

void test_tomorrow_note() {
  const long today = day(2026, 12, 7);
  List l;
  add(l, today + 1, "Gelber Sack", today);
  add(l, today + 1, "Papier", today);
  add(l, today + 3, "Restmüll", today);
  char note[64];
  tomorrowNote(l, today, 17 * 60 + 59, i18n::Lang::De, note, sizeof(note));
  CHECK_STR(note, "");  // before 18:00
  tomorrowNote(l, today, 18 * 60, i18n::Lang::De, note, sizeof(note));
  CHECK_STR(note, "Morgen: Gelbe Tonne, Papier");
  tomorrowNote(l, today, 21 * 60, i18n::Lang::En, note, sizeof(note));
  CHECK_STR(note, "Tomorrow: Recycling, Paper");
  tomorrowNote(l, today + 1, 19 * 60, i18n::Lang::De, note, sizeof(note));
  CHECK_STR(note, "");  // nothing the day after
}

}  // namespace

int main() {
  test_kinds();
  test_period();
  test_list();
  test_tomorrow_note();
  return finish("waste");
}

// Host test for src/widgets/WeatherLayout.h (stage 8, C8): the weather box's design per size.
// Run: tests/host/run.sh
#include <initializer_list>

#include "src/widgets/WeatherLayout.h"
#include "tests/host/check.h"

namespace {

using namespace wxlayout;

bool inside(const Area& a, int w, int h) { return !a.h || (a.x >= 0 && a.y >= 0 && a.x + a.w <= w && a.y + a.h <= h); }
bool apart(const Area& a, const Area& b) {
  if (!a.h || !b.h) return true;
  return a.y + a.h <= b.y || b.y + b.h <= a.y || a.x + a.w <= b.x || b.x + b.w <= a.x;
}

void test_designs() {
  const Geometry mini = layoutFor(196, 150);
  CHECK(mini.design == Design::Mini && mini.days.h == 0 && mini.details.h == 0);
  const Geometry row = layoutFor(796, 150);  // a full-width row: now on the left, days across the rest
  CHECK(row.design == Design::Row && row.now.w < 400 && row.dayCount >= 5);
  CHECK(row.days.x >= row.now.x + row.now.w);
  CHECK_EQ(row.firstDay, 1);                    // today is the now block
  CHECK_EQ(layoutFor(796, 452).firstDay, 0);
  const Geometry half = layoutFor(396, 150);
  CHECK(half.design == Design::Row && half.dayCount >= 2);
  const Geometry two = layoutFor(396, 300);  // 2 x 2: now, details below
  CHECK(two.design == Design::Panel && two.details.h > 0 && two.detailCols == 2);
  const Geometry wide2 = layoutFor(796, 300);  // 4 x 2: now + details on top, the days below
  CHECK(wide2.details.h > 0 && wide2.dayCount == 7 && wide2.details.x > wide2.now.x);
  const Geometry full = layoutFor(796, 452);  // the whole screen: big now, details, days
  CHECK(full.design == Design::Full && full.bigDigits && full.dayCount == 7);
  const Geometry tall = layoutFor(396, 452);
  CHECK(tall.details.h > 0 && tall.dayCount == 4);
  for (int w : {196, 396, 596, 796})
    for (int h : {150, 300, 452}) {
      const Geometry g = layoutFor(w, h);
      const Area parts[] = {g.now, g.details, g.days};
      for (const Area& a : parts) CHECK(inside(a, w, h));
      for (int i = 0; i < 3; i++)
        for (int j = i + 1; j < 3; j++) CHECK(apart(parts[i], parts[j]));
      CHECK(g.dayCount <= 7);
      if (g.days.h) CHECK(g.dayCount * DAY_W <= g.days.w);
    }
}

void test_details() {
  // The detail items in order of importance; as many as fit.
  CHECK_EQ(detailCapacity(layoutFor(396, 300)), 6);
  CHECK(detailCapacity(layoutFor(796, 452)) >= 8);
  CHECK_EQ(detailCapacity(layoutFor(196, 150)), 0);
}

}  // namespace

using wxlayout::compass;

void test_compass() {
  CHECK_STR(compass(0, true), "N");
  CHECK_STR(compass(225, true), "SW");
  CHECK_STR(compass(90, false), "E");
  CHECK_STR(compass(90, true), "O");
  CHECK_STR(compass(350, false), "N");
  CHECK_STR(compass(-45, false), "NW");
}

int main() {
  test_compass();
  test_designs();
  test_details();
  return finish("weather layout");
}

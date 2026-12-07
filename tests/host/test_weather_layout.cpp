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
  CHECK(mini.design == Design::Mini && mini.days.h == 0 && mini.details.h == 0 && mini.outlook.h == 0);
  const Geometry row = layoutFor(796, 150);  // a full-width row: now on the left, days across the rest
  CHECK(row.design == Design::Row && row.now.w < 400 && row.dayCount >= 5);
  CHECK(row.days.x >= row.now.x + row.now.w);
  CHECK_EQ(row.firstDay, 1);                    // today is the now block
  const Geometry half = layoutFor(396, 150);
  CHECK(half.design == Design::Row && half.dayCount >= 2);
  // Build 91 (owner: "more into the direction of TRMNL"): today and tomorrow as rows (condition, UV,
  // rain, min / max) instead of the week in the larger boxes.
  const Geometry two = layoutFor(396, 300);  // 2 x 2: now on top, today / tomorrow below
  CHECK(two.design == Design::Panel && two.outlook.h > 0 && two.details.h == 0 && two.dayCount == 0);
  const Geometry wide2 = layoutFor(796, 300);  // 4 x 2: now on the left, details and the outlook right
  CHECK(wide2.design == Design::Panel && wide2.details.h > 0 && wide2.outlook.h > 0 && wide2.bigDigits);
  CHECK(wide2.details.x >= wide2.now.x + wide2.now.w);
  const Geometry full = layoutFor(796, 452);  // the whole screen: TRMNL's arrangement
  CHECK(full.design == Design::Full && full.hugeDigits && full.outlook.h >= 140 && full.dayCount == 0);
  CHECK(full.side.w > 0 && full.side.x > full.now.x);  // feels like, humidity, dew point, condition
  const Geometry tall = layoutFor(396, 452);
  CHECK(tall.details.h > 0 && tall.outlook.h > 0);
  for (int w : {196, 396, 596, 796})
    for (int h : {150, 300, 452}) {
      const Geometry g = layoutFor(w, h);
      const Area parts[] = {g.now, g.side, g.details, g.days, g.outlook};
      for (const Area& a : parts) CHECK(inside(a, w, h));
      for (int i = 0; i < 5; i++)
        for (int j = i + 1; j < 5; j++) CHECK(apart(parts[i], parts[j]));
      CHECK(g.dayCount <= 7);
      if (g.days.h) CHECK(g.dayCount * DAY_W <= g.days.w);
    }
}

void test_details() {
  CHECK_EQ(detailCapacity(layoutFor(396, 452)), 6);
  CHECK_EQ(detailCapacity(layoutFor(796, 300)), 6);
  CHECK_EQ(detailCapacity(layoutFor(196, 150)), 0);
}

// No "-0°" (build 90 printed it for -0.3 °C).
void test_temp_text() {
  char b[8];
  tempText(-0.3f, b, sizeof(b));
  CHECK_STR(b, "0°");
  tempText(-2.6f, b, sizeof(b));
  CHECK_STR(b, "-3°");
  tempText(4.5f, b, sizeof(b));
  CHECK_STR(b, "5°");
  // Stage 10: Classic's row and the sleep screen ("max / min" in %.0f's rounding) without "-0°".
  char m[24];
  wxlayout::maxMinText(3.4f, -0.4f, m, sizeof(m));
  CHECK_STR(m, "3° / 0°");
  wxlayout::maxMinText(-0.2f, -4.7f, m, sizeof(m));
  CHECK_STR(m, "0° / -5°");
  wxlayout::maxMinText(12.6f, 7.2f, m, sizeof(m));
  CHECK_STR(m, "13° / 7°");
}

}  // namespace

using wxlayout::compass;
using wxlayout::tempText;

void test_compass() {
  CHECK_STR(compass(0, true), "N");
  CHECK_STR(compass(225, true), "SW");
  CHECK_STR(compass(90, false), "E");
  CHECK_STR(compass(90, true), "O");
  CHECK_STR(compass(350, false), "N");
  CHECK_STR(compass(-45, false), "NW");
}

int main() {
  test_temp_text();
  test_compass();
  test_designs();
  test_details();
  return finish("weather layout");
}

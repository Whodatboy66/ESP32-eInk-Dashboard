// Host test (build 92): every icon and large-value character something draws is in its font. The
// icon fonts hold only the glyphs in use (tools/fonts/fonts.txt); a missing one would leave a gap on
// the screen without any error. Run: tests/host/run.sh
#include "src/services/ServiceParsers.h"
#include "src/ui/GlyphText.h"
#include "src/ui/Icons.h"
#include "src/ui/fonts/MDI_22_Sparse.h"
#include "src/ui/fonts/MDI_80_Sparse.h"
#include "src/ui/fonts/WxValue_44.h"
#include "tests/host/check.h"

using glyphtext::findGlyph;

namespace {

// The constants of src/ui/Icons.h the widgets draw (all in the 22 px font).
void test_widget_icons() {
  const uint32_t icons[] = {MDI_HUMIDITY, MDI_THERMOMETER, MDI_CLOCK,  MDI_LAYERS, MDI_BED,
                            MDI_NOZZLE,   MDI_PRINT_ON,    MDI_ALERT,  MDI_WIND,   MDI_SUNRISE,
                            MDI_SUNSET,   MDI_UMBRELLA,    MDI_WATER,  MDI_UV,     MDI_CLOUDY,
                            MDI_BATTERY_FULL, MDI_ARROW_UP, MDI_ARROW_DOWN, MDI_EQUAL, MDI_PACKAGE,
                            MDI_TRUCK,    MDI_PACKAGE_DELIVERED, MDI_BIN, MDI_BIN_OUTLINE, MDI_LEAF, MDI_NEWSPAPER,
                            MDI_RECYCLE,  MDI_BOTTLE};
  for (uint32_t code : icons) {
    if (!findGlyph(&MDI_22_Sparse, code)) std::printf("missing in MDI_22_Sparse: %X\n", (unsigned)code);
    CHECK(findGlyph(&MDI_22_Sparse, code) != nullptr);
  }
}

// The status bar's battery: MDI_BATTERY_10 + (tenths - 1) for 1..9 tenths (StatusBar.cpp).
void test_battery_levels() {
  for (int tenths = 1; tenths <= 9; tenths++) CHECK(findGlyph(&MDI_22_Sparse, MDI_BATTERY_10 + (tenths - 1)) != nullptr);
}

// Every weather icon: large (80 px) in the weather box, small (22 px) in the rows of days.
void test_weather_icons() {
  for (int code = -1; code <= 100; code++) {
    const uint32_t icon = svc::weatherIcon(code);
    if (!findGlyph(&MDI_80_Sparse, icon) || !findGlyph(&MDI_22_Sparse, icon))
      std::printf("weather code %d: icon %X missing\n", code, (unsigned)icon);
    CHECK(findGlyph(&MDI_80_Sparse, icon) != nullptr);
    CHECK(findGlyph(&MDI_22_Sparse, icon) != nullptr);
  }
}

// The large weather values: whole numbers, "%", "-" and "°" (Widgets.cpp bigValue).
void test_large_values() {
  for (const char* s = "0123456789%-"; *s; s++) CHECK(findGlyph(&WxValue_44, (uint32_t)*s) != nullptr);
  CHECK(findGlyph(&WxValue_44, 0xB0) != nullptr);
}

}  // namespace

int main() {
  test_widget_icons();
  test_battery_levels();
  test_weather_icons();
  test_large_values();
  return finish("icon coverage");
}

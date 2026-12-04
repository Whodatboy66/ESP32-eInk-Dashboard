#pragma once
// The widgets the layout engine places (src/layout/): what each one is in the layout table, its
// metrics, and when it counts as configured (its setting is filled in).
#include <stdint.h>

#include "../i18n/Strings.h"
#include "../layout/Templates.h"

// No hint: the widget needs no settings (text() of it is "").
constexpr i18n::S NO_HINT = i18n::S::Count;

struct WidgetInfo {
  layouts::WidgetId id;
  const char* key;           // setup page / NVS ("weather")
  i18n::S name;              // shown in the setup app (tr())
  int layoutId;              // ID in the layout table (getLayout(), box:: in Widgets.h)
  int refresh;               // minutes: LayoutItem::Refresh (the status bar, the printer's poll, the app's "old" note)
  i18n::S hint;              // what to set up when its settings are missing (box layouts, the app)
};

// A widget placed in a box layout whose settings are missing: its box shows the hint instead.
struct MissingHint {
  layouts::WidgetId id;
  layouts::Rect rect;
};
extern MissingHint missingHints[layouts::WIDGET_COUNT];
extern int missingHintCount;

const WidgetInfo& widgetInfo(layouts::WidgetId id);
// The widgets shown whatever is switched off: the status bar and the clock.
inline uint16_t alwaysShown() {
  return layouts::widgetBit(layouts::WidgetId::StatusBar) | layouts::widgetBit(layouts::WidgetId::Clock);
}
// Widgets whose setting is filled in (status bar, clock and month view always).
uint16_t configuredWidgets();
// Widgets shown: configured and switched on (status bar and clock always).
uint16_t enabledWidgets();
// Builds the layout table (layout[], Widgets.h) for the configured template and widgets.
layouts::Result loadLayout();
// The last loaded layout's signature before a printer merge (a merge is no layout change: no
// downloads), and whether the printer's box went to a neighbour (stage 8, B5).
extern uint32_t layoutBaseSignature;
// Stage 8 part C: the layout of screen `index` (0 = the configured one); "privacy" is PRIVACY_BOXES.
layouts::Result loadScreen(int index);
extern const char* const PRIVACY_BOXES;
extern const char* const PRIVACY_PICTURE_BOXES;
extern bool screenPicture;  // part D: the shown screen is the privacy screen with the picture of the day
extern bool layoutMerged;
// The same for a layout that isn't saved (the setup app's exact preview): template key, box string
// (for "custom") and the widgets switched on (templates).
layouts::Result loadLayoutFrom(const char* tpl, const char* boxes, uint16_t showMask);

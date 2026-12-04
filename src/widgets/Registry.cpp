#include "Registry.h"
#include "../services/Bambu.h"
#include "PrinterLayout.h"

#include <stdio.h>
#include <string.h>

#include "../../app.h"
#include "../layout/BoxLayout.h"
#include "Widgets.h"

using layouts::WidgetId;

namespace {
// Indexed by WidgetId. Metrics and refresh as in the original fixed layout.
using i18n::S;
const WidgetInfo WIDGETS[layouts::WIDGET_COUNT] = {
    {WidgetId::StatusBar, layouts::WIDGET_KEYS[0], S::WStatusBar, box::STATUS, 0, 0, 60, NO_HINT},
    {WidgetId::Clock, layouts::WIDGET_KEYS[1], S::WClock, box::CLOCK, 10, 10, 1, NO_HINT},
    {WidgetId::Weather, layouts::WIDGET_KEYS[2], S::WWeather, box::WEATHER, 0, 100, 360, S::HintWeather},
    {WidgetId::Agenda, layouts::WIDGET_KEYS[3], S::WAgenda, box::AGENDA, 22, 10, 60, S::HintAgenda},
    {WidgetId::Month, layouts::WIDGET_KEYS[4], S::WMonth, box::MONTH, 28, 210, 60, NO_HINT},
    {WidgetId::Stocks, layouts::WIDGET_KEYS[5], S::WStocks, box::STOCKS, 22, 10, 60, S::HintStocks},
    {WidgetId::Tracking, layouts::WIDGET_KEYS[6], S::WTracking, box::TRACKING, 22, 0, 120, S::HintTracking},
    {WidgetId::Printer, layouts::WIDGET_KEYS[7], S::WPrinter, box::PRINTER, 22, 70, 4, S::HintPrinter},
    // Personal widgets (stage 4): local data, drawn on full refreshes and when the date changes.
    {WidgetId::Tasks, layouts::WIDGET_KEYS[8], S::WTasks, box::TASKS, 22, 0, 1440, S::HintTasks},
    {WidgetId::Notes, layouts::WIDGET_KEYS[9], S::WNote, box::NOTE, 22, 0, 1440, S::HintNote},
    {WidgetId::Birthdays, layouts::WIDGET_KEYS[10], S::WBirthdays, box::BIRTHDAYS, 22, 0, 1440, S::HintBirthdays},
};
}  // namespace

const WidgetInfo& widgetInfo(WidgetId id) {
  return WIDGETS[static_cast<int>(id)];
}

uint16_t configuredWidgets() {
  uint16_t m = layouts::widgetBit(WidgetId::StatusBar) | layouts::widgetBit(WidgetId::Clock) | layouts::widgetBit(WidgetId::Month);
  if (weather_location[0]) m |= layouts::widgetBit(WidgetId::Weather);
  if (hasIcsFeeds()) m |= layouts::widgetBit(WidgetId::Agenda);
  if (stock_symbols[0]) m |= layouts::widgetBit(WidgetId::Stocks);
  if (pkge_api_key[0]) m |= layouts::widgetBit(WidgetId::Tracking);
  // Printer status (MQTT) or MakerWorld stats: either is enough for the widget.
  if (mqtt_ip[0] || makerworld_uid[0]) m |= layouts::widgetBit(WidgetId::Printer);
  if (user_content & USER_HAS_TASKS) m |= layouts::widgetBit(WidgetId::Tasks);
  if (user_content & USER_HAS_NOTE) m |= layouts::widgetBit(WidgetId::Notes);
  if ((user_content & USER_HAS_BIRTHDAYS) || bday_url[0]) m |= layouts::widgetBit(WidgetId::Birthdays);
  return m;
}

uint16_t enabledWidgets() {
  uint16_t always = layouts::widgetBit(WidgetId::StatusBar) | layouts::widgetBit(WidgetId::Clock);
  return configuredWidgets() & (widget_show_mask | always);
}

uint32_t layoutBaseSignature = 0;
bool layoutMerged = false;

MissingHint missingHints[layouts::WIDGET_COUNT];
int missingHintCount = 0;

// Fills the layout table from an engine result.
static void fillTable(const layouts::Result& r) {
  layoutCount = 0;
  for (int i = 0; i < r.count && layoutCount < MAXLAYOUTS; i++) {
    const WidgetInfo& w = widgetInfo(r.items[i].id);
    LayoutItem& l = layout[layoutCount++];
    memset(&l, 0, sizeof(l));
    l.ID = w.layoutId;
    l.PosX = r.items[i].rect.x;
    l.PosY = r.items[i].rect.y;
    l.Width = r.items[i].rect.w;
    l.Height = r.items[i].rect.h;
    if (r.items[i].id == WidgetId::StatusBar && r.items[i].rect.x == 0) {
      l.PosX += 4;  // full-width bar: keep text and icons off the panel edge
      l.Width -= 8;
    }
    if (r.items[i].grid) {
      // Grid cells touch each other and the frame: keep a few pixels to the left. (Stocks and the
      // printer view use fixed columns up to 400 px, so this stays small.)
      constexpr int PAD_LEFT = 4;
      l.PosX += PAD_LEFT;
      l.Width -= PAD_LEFT;
    }
    l.RowHeight = w.rowHeight;
    l.ColWidth = w.colWidth;
    l.Refresh = w.refresh;
    l.Active = true;
    l.Grid = r.items[i].grid;
    // Clock Option left empty: updateClock() then uses the Timezone from the setup page.
    if (r.items[i].id == WidgetId::Printer)
      snprintf(l.Option, sizeof(l.Option), "%s", printer_name[0] ? printer_name : "Bambu");
  }
}

layouts::Result loadLayoutFrom(const char* tpl, const char* boxes, uint16_t showMask) {
  missingHintCount = 0;
  layouts::Result r;
  layouts::BoxLayout box;
  if (tpl && strcmp(tpl, "custom") == 0) {
    // The setup app's boxes: what the user placed, no gap filling; clock and status bar optional.
    // A widget without its settings keeps its box and shows a hint there.
    if (layouts::parseBoxes(boxes, box)) {
      uint16_t missing = 0;
      r = layouts::buildBoxes(box, configuredWidgets(), &missing);
      for (int w = 0; w < layouts::WIDGET_COUNT && !r.fellBack; w++) {
        WidgetId id = static_cast<WidgetId>(w);
        const layouts::Box* b = layouts::boxOf(box, id);
        if (!(missing & layouts::widgetBit(id)) || !b) continue;
        missingHints[missingHintCount++] = MissingHint{id, layouts::boxRect(*b, box.statusBar)};
      }
    } else {
      uint16_t always = layouts::widgetBit(WidgetId::StatusBar) | layouts::widgetBit(WidgetId::Clock);
      r = layouts::buildLayout(layouts::classicTemplate(), configuredWidgets() & (showMask | always));
      r.fellBack = true;
    }
  } else {
    uint16_t always = layouts::widgetBit(WidgetId::StatusBar) | layouts::widgetBit(WidgetId::Clock);
    r = layouts::buildLayout(layouts::templateByKey(tpl), configuredWidgets() & (showMask | always));
  }
  layoutBaseSignature = layouts::signature(r);
  // Stage 8 (B5): a switched-off printer whose box would show the printer's own view gives the box to
  // a neighbour (printer_merge, or one that makes a rectangle with it); no neighbour: the box stays.
  layoutMerged = false;
  if (printerOff && prnlayout::showIdlePrinter(makerworld_uid[0] != '\0', printer_idle)) {
    int printerIdx = -1, preferred = -1;
    for (int i = 0; i < r.count; i++) {
      if (r.items[i].id == WidgetId::Printer) printerIdx = i;
      else if (printer_merge[0] && !strcmp(layouts::WIDGET_KEYS[static_cast<int>(r.items[i].id)], printer_merge))
        preferred = i;
    }
    if (printerIdx >= 0) layoutMerged = layouts::mergeInto(r, printerIdx, layouts::mergeTarget(r, printerIdx, preferred));
  }
  fillTable(r);
  return r;
}

layouts::Result loadLayout() {
  return loadLayoutFrom(layout_template, layout_boxes, widget_show_mask);
}

// Stage 8 part C: screen 0 is the configured layout; screens 1-3 a template key, own boxes ("v1;...")
// or "privacy" (build 90; build 89's "sleep" reads as it): a large clock with the date and the weather,
// no status bar, nothing personal (part D adds the picture of the day).
const char* const PRIVACY_BOXES = "v1;sb0;0,0,4,2,clock;0,2,4,1,weather";
// Part D: with the picture of the day only the clock's box at the bottom right (Picture.cpp draws the rest).
const char* const PRIVACY_PICTURE_BOXES = "v1;sb0;0,0,3,3,-;3,0,1,2,-;3,2,1,1,clock";  // empty boxes: no gaps
bool screenPicture = false;

layouts::Result loadScreen(int index) {
  screenPicture = false;
  if (index <= 0 || index >= screen_count || index > 3) return loadLayout();
  const char* spec = screen_layout[index - 1];
  if (!strcmp(spec, "privacy") || !strcmp(spec, "sleep")) {
    screenPicture = picture_on;
    return loadLayoutFrom("custom", picture_on ? PRIVACY_PICTURE_BOXES : PRIVACY_BOXES, widget_show_mask);
  }
  if (!strncmp(spec, "v1;", 3)) return loadLayoutFrom("custom", spec, widget_show_mask);
  return loadLayoutFrom(spec[0] ? spec : layout_template, layout_boxes, widget_show_mask);
}

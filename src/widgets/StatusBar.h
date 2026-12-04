#pragma once
// Status bar (layout ID 128): the date (full width) with a holiday, the power note, problems, screen
// dots, "Update available" or the firmware version, and the printer, Wi-Fi and battery icons.
struct LayoutItem;
void drawStatus(LayoutItem* item);
// Problems as a small mark in the bottom-right corner (layouts without the status bar).
void drawProblemCorner();

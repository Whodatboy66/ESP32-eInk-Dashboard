#pragma once
// Text helpers of the widgets in the screen font (build 92: from Personal.cpp, which most widgets
// included only for them).
#include <stddef.h>
#include <stdint.h>

// The width of text in the screen font.
int textWidth(const char* text);
// The text cut to maxWidth pixels, with "…" when it was cut (never splitting a character).
void fitToWidth(const char* text, int maxWidth, char* out, size_t cap);
// Draws text cut to maxWidth pixels, with "…" when it was cut.
void drawFittedString(int16_t x, int16_t y, int maxWidth, const char* text, uint16_t color);
// White text in a black box that ends at xRight (an overdue date, "Today", the "old" badge);
// returns the box's width.
int drawInverted(int16_t xRight, int16_t y, const char* text);

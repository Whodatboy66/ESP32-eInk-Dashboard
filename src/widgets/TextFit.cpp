#include "TextFit.h"

#include <string.h>

#include "../personal/PersonalText.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "Widgets.h"

using personal::utf8Decode;

int textWidth(const char* text) { return getSparseStringWidth(&epaperFont, text); }

void drawFittedString(int16_t x, int16_t y, int maxWidth, const char* text, uint16_t color) {
  if (maxWidth <= 0) return;
  if (getSparseStringWidth(&epaperFont, text) <= maxWidth) {
    drawSparseString(&epaperFont, x, y, text, color);
    return;
  }
  static const char* const ELLIPSIS = "\xE2\x80\xA6";  // …
  int ellW = getSparseStringWidth(&epaperFont, ELLIPSIS);
  char buf[256];
  size_t used = 0;
  for (const char* p = text; *p;) {
    int len;
    utf8Decode(p, &len);
    if (used + len + 4 >= sizeof(buf)) break;
    memcpy(buf + used, p, len);
    buf[used + len] = '\0';
    if (getSparseStringWidth(&epaperFont, buf) + ellW > maxWidth) {
      buf[used] = '\0';
      break;
    }
    used += len;
    p += len;
  }
  while (used && buf[used - 1] == ' ') buf[--used] = '\0';
  strcat(buf, ELLIPSIS);
  drawSparseString(&epaperFont, x, y, buf, color);
}

int drawInverted(int16_t xRight, int16_t y, const char* text) {
  int w = getSparseStringWidth(&epaperFont, text);
  int x = xRight - w;
  canvas().fillRect(x - 3, y - 15, w + 6, 19, GxEPD_BLACK);
  drawSparseString(&epaperFont, x, y, text, GxEPD_WHITE);
  return w + 6;
}

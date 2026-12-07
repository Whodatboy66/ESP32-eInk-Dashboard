#include "TextFit.h"

#include <string.h>

#include "../personal/PersonalText.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "Widgets.h"

using personal::utf8Decode;

int textWidth(const char* text) { return getSparseStringWidth(&epaperFont, text); }

void fitToWidth(const char* text, int maxWidth, char* out, size_t cap) {
  if (!cap) return;
  out[0] = '\0';
  if (maxWidth <= 0) return;
  if (getSparseStringWidth(&epaperFont, text) <= maxWidth) {
    snprintf(out, cap, "%s", text);
    return;
  }
  static const char* const ELLIPSIS = "\xE2\x80\xA6";  // …
  const int ellW = getSparseStringWidth(&epaperFont, ELLIPSIS);
  size_t used = 0;
  for (const char* p = text; *p;) {
    int len;
    utf8Decode(p, &len);
    if (used + len + 4 >= cap) break;
    memcpy(out + used, p, len);
    out[used + len] = '\0';
    if (getSparseStringWidth(&epaperFont, out) + ellW > maxWidth) {
      out[used] = '\0';
      break;
    }
    used += len;
    p += len;
  }
  while (used && out[used - 1] == ' ') out[--used] = '\0';
  strcat(out, ELLIPSIS);
}

void drawFittedString(int16_t x, int16_t y, int maxWidth, const char* text, uint16_t color) {
  if (maxWidth <= 0) return;
  char buf[256];
  fitToWidth(text, maxWidth, buf, sizeof(buf));
  drawSparseString(&epaperFont, x, y, buf, color);
}

int drawInverted(int16_t xRight, int16_t y, const char* text) {
  int w = getSparseStringWidth(&epaperFont, text);
  int x = xRight - w;
  canvas().fillRect(x - 3, y - 15, w + 6, 19, GxEPD_BLACK);
  drawSparseString(&epaperFont, x, y, text, GxEPD_WHITE);
  return w + 6;
}

// The picture of the day on the privacy screen (stage 8 part D): the picture from the top, a white
// band with title and artist at the bottom, the clock's box (bottom right, 200 x 160) left white.
#include <cstdio>

#include "../services/Picture.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "Personal.h"
#include "Widgets.h"

namespace {
constexpr int CLOCK_X = 600, CLOCK_Y = 320;  // the privacy screen's clock box (v1;sb0;3,2,1,1,clock)
}  // namespace

void drawPicture(const uint8_t* buf, const picture::Meta& meta) {
  canvas().drawBitmap(0, 0, buf, picture::WIDTH, picture::HEIGHT, GxEPD_BLACK);
  canvas().fillRect(0, picture::HEIGHT, CLOCK_X, 480 - picture::HEIGHT, GxEPD_WHITE);
  canvas().fillRect(CLOCK_X, CLOCK_Y, 800 - CLOCK_X, 480 - CLOCK_Y, GxEPD_WHITE);
  char line[180];
  if (meta.artist[0]) snprintf(line, sizeof(line), "%s \xE2\x80\x93 %s", meta.title, meta.artist);
  else snprintf(line, sizeof(line), "%s", meta.title);
  drawFittedString(6, 472, CLOCK_X - 12, line, GxEPD_BLACK);
}

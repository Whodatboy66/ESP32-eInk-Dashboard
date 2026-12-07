#include "GiftScreen.h"

#include <string.h>

#include "../../app.h"
#include "../core/GiftMode.h"
#include "../personal/Notes.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"
#include "Widgets.h"

namespace {

constexpr int W = 800, H = 480;
constexpr int CX = W / 2;
constexpr int FRAME = 24;   // the outer frame's inset
constexpr int BOW_Y = 34;   // the bow's knot, on the frame's top edge

// A frame of two lines: a thick outer one and a thin inner one.
void drawFrame() {
  for (int i = 0; i < 5; i++) canvas().drawRect(FRAME + i, FRAME + i, W - 2 * (FRAME + i), H - 2 * (FRAME + i), GxEPD_BLACK);
  canvas().drawRect(FRAME + 12, FRAME + 12, W - 2 * (FRAME + 12), H - 2 * (FRAME + 12), GxEPD_BLACK);
}

// One loop of the bow as an outlined triangle pointing away from the knot (dir -1 left, +1 right).
void drawLoop(int dir) {
  const int tipX = CX + dir * 18, endX = CX + dir * 96;
  canvas().fillTriangle(tipX, BOW_Y, endX, BOW_Y - 30, endX, BOW_Y + 30, GxEPD_BLACK);
  canvas().fillTriangle(tipX + dir * 14, BOW_Y, endX - dir * 7, BOW_Y - 20, endX - dir * 7, BOW_Y + 20, GxEPD_WHITE);
}

// The bow: white behind it (it sits on the frame), two loops, two tails, the knot.
void drawBow() {
  canvas().fillRect(CX - 104, BOW_Y - 34, 208, 104, GxEPD_WHITE);
  drawLoop(-1);
  drawLoop(1);
  canvas().fillTriangle(CX - 6, BOW_Y + 8, CX - 44, BOW_Y + 64, CX - 22, BOW_Y + 68, GxEPD_BLACK);
  canvas().fillTriangle(CX + 6, BOW_Y + 8, CX + 44, BOW_Y + 64, CX + 22, BOW_Y + 68, GxEPD_BLACK);
  canvas().fillRoundRect(CX - 16, BOW_Y - 14, 32, 28, 7, GxEPD_BLACK);
}

}  // namespace

void drawGiftScreen(const char* greeting) {
  drawFrame();
  drawBow();
  const char* text = gift::greetingOr(greeting, ui_lang);
  // Up to three lines of the greeting, centred in the space under the bow.
  auto width = [](const char* s, int len) {
    char buf[gift::GREETING_MAX];
    if (len >= (int)sizeof(buf)) len = sizeof(buf) - 1;
    memcpy(buf, s, len);
    buf[len] = '\0';
    return (int)getSparseStringWidth(&Greeting_36, buf);
  };
  personal::TextLine lines[3];
  bool cut = false;
  const int n = personal::wrapText(text, W - 2 * FRAME - 80, width, lines, 3, &cut);
  constexpr int LINE = 50;
  int y = 270 - (n - 1) * LINE / 2;
  for (int i = 0; i < n; i++, y += LINE) {
    char buf[gift::GREETING_MAX];
    int len = lines[i].len < (int)sizeof(buf) - 1 ? lines[i].len : (int)sizeof(buf) - 1;
    memcpy(buf, text + lines[i].start, len);
    buf[len] = '\0';
    drawSparseStringCentered(&Greeting_36, CX, y, buf, GxEPD_BLACK);
  }
  drawSparseStringCentered(&epaperFont, CX, H - FRAME - 30, tr(i18n::S::GiftTap), GxEPD_BLACK);
}

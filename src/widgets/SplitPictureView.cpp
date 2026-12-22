// The Picture box of a layout: the split picture (see services/SplitPicture.h).
#include "../services/SplitPicture.h"
#include "../ui/Canvas.h"
#include "../ui/Fonts.h"
#include "../ui/SparseFont.h"
#include "TextFit.h"
#include "Widgets.h"

namespace {
const uint8_t* shownBuf = nullptr;
picture::Meta shownMeta;
}  // namespace

void setSplitPicture(const uint8_t* buf, const picture::Meta& meta) {
  shownBuf = buf;
  shownMeta = meta;
}

void splitPictureWidget(LayoutItem* item) {
  if (!item) return;
  if (!shownBuf) {
    const char* msg = tr(i18n::S::PictureNotLoaded);
    const SparseGFXfont* font = &Heading_22;
    if (getSparseStringWidth(font, msg) > item->Width - 12) font = &epaperFont;
    drawSparseStringCentered(font, item->PosX + item->Width / 2, item->PosY + item->Height / 2, msg, GxEPD_BLACK);
    return;
  }
  const int x = item->PosX + (item->Width - splitpicture::WIDTH) / 2;
  const int y = item->PosY + (item->Height - splitpicture::HEIGHT) / 2;
  canvas().drawBitmap(x, y, shownBuf, splitpicture::WIDTH, splitpicture::HEIGHT, GxEPD_BLACK);
  const int below = item->PosY + item->Height - (y + splitpicture::HEIGHT);
  if (below >= 20 && shownMeta.title[0])
    drawFittedString(item->PosX + 6, item->PosY + item->Height - 6, item->Width - 12, shownMeta.title, GxEPD_BLACK);
}

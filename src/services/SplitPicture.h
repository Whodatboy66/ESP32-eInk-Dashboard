#pragma once
// The split picture: picture-split.bin (400 x 452) from the "picture" pre-release, shown in the
// Picture box of a layout. Separate from the picture of the day (Picture.h, picture.bin, privacy
// screen), which it does not change: its own download, buffer, day and retry time.
#include <cstddef>
#include <cstdint>

#include "PictureRules.h"  // picture::Meta and picture::pictureDue, used as they are

struct LayoutItem;

namespace splitpicture {
constexpr int WIDTH = 400, HEIGHT = 452;
constexpr size_t BYTES = WIDTH / 8 * HEIGHT;  // 22,600: 1 bit, rows of 50 bytes, 1 = black
}  // namespace splitpicture

// Downloads picture.json and picture-split.bin; buf must hold splitpicture::BYTES. False on any failure.
bool fetchSplitPicture(uint8_t* buf, picture::Meta& meta);
// Last loaded picture, kept on the userdata partition: buf must hold splitpicture::BYTES.
// Lets a full redraw show the previous picture when Wi-Fi is skipped or a download fails.
bool loadCachedSplitPicture(uint8_t* buf, picture::Meta& meta);
bool saveCachedSplitPicture(const uint8_t* buf, const picture::Meta& meta);
// What the Picture box draws on this screen (nullptr: not loaded, the box says "at the next try").
void setSplitPicture(const uint8_t* buf, const picture::Meta& meta);
// The Picture box: the bitmap centred in the box (never scaled), the title in a free strip below it.
void splitPictureWidget(LayoutItem* item);

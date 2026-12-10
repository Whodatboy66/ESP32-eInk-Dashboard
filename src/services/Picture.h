#pragma once
// The picture of the day: downloaded from the "picture" pre-release straight into a
// buffer, drawn once and not stored.
#include <cstddef>
#include <cstdint>

#include "PictureRules.h"

// Downloads picture.json and picture.bin; buf must hold picture::BYTES. False on any failure.
bool fetchPicture(uint8_t* buf, picture::Meta& meta);
// Draws it from the top of the screen, a white band at the bottom with title and artist, the clock's
// place (bottom right, 200 x 160) left white.
void drawPicture(const uint8_t* buf, const picture::Meta& meta);

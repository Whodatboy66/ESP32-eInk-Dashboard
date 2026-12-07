#pragma once
// A QR code as SVG (stage 9 part C: the app's quick-start card prints the device's QR codes, so the
// app needs no QR library). Plain C++ over qrcodegen, tested on the PC (tests/host/test_qr_svg.cpp).
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include "qr/qrcodegen.h"

namespace qrsvg {

constexpr int MAX_VERSION = 8;  // as the screen's QR codes: up to about 150 characters

// Writes the SVG into out: a white square with 4 modules of quiet zone and one path of the dark
// modules, a "M x y h w v1 h-w z" per run in a row. Returns its length; 0 if the text doesn't fit a
// QR code of MAX_VERSION or out is too small.
inline size_t write(const char* text, char* out, size_t cap) {
  static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(MAX_VERSION)];
  static uint8_t tmp[qrcodegen_BUFFER_LEN_FOR_VERSION(MAX_VERSION)];
  if (!cap || !qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, MAX_VERSION,
                                     qrcodegen_Mask_AUTO, true))
    return 0;
  const int n = qrcodegen_getSize(qr);
  size_t len = 0;
  auto put = [&](const char* fmt, int a, int b, int c) {
    if (len >= cap) return;
    const int k = std::snprintf(out + len, cap - len, fmt, a, b, c, c);
    len = k < 0 ? cap : len + (size_t)k;
  };
  put("<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 %d %d\" shape-rendering=\"crispEdges\">"
      "<rect width=\"100%%\" height=\"100%%\" fill=\"#fff\"/><path d=\"", n + 8, n + 8, 0);
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n;) {
      if (!qrcodegen_getModule(qr, c, r)) {
        c++;
        continue;
      }
      int w = 0;
      while (c + w < n && qrcodegen_getModule(qr, c + w, r)) w++;
      put("M%d %dh%dv1h-%dz", c + 4, r + 4, w);
      c += w;
    }
  }
  put("\"/></svg>", 0, 0, 0);
  return len < cap ? len : 0;
}

}  // namespace qrsvg

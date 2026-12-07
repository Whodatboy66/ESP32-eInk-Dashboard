// needs: qrcodegen
// Host test for src/ui/QrSvg.h (stage 9 part C): the quick-start card's QR codes as SVG cover exactly
// the dark modules of the QR code. Run: tests/host/run.sh
#include <cstdlib>
#include <cstring>

#include "src/ui/QrSvg.h"
#include "tests/host/check.h"

namespace {

// The modules the path covers: the sum of its runs' widths.
int coveredModules(const char* svg) {
  int sum = 0;
  for (const char* p = std::strstr(svg, "d=\""); p && (p = std::strchr(p, 'h'));) {
    const int w = std::atoi(p + 1);
    if (w > 0) sum += w;
    p = std::strchr(p, 'z');
  }
  return sum;
}

void test_matches_the_code() {
  const char* text = "WIFI:T:WPA;S:Dashboard-Setup;P:k7m2p9x4;;";
  static char svg[24 * 1024];
  const size_t n = qrsvg::write(text, svg, sizeof(svg));
  CHECK(n > 0 && n == std::strlen(svg));
  CHECK(!std::strncmp(svg, "<svg ", 5));
  CHECK(std::strstr(svg, "</svg>") != nullptr);
  uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(qrsvg::MAX_VERSION)], tmp[sizeof(qr)];
  CHECK(qrcodegen_encodeText(text, tmp, qr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN, qrsvg::MAX_VERSION,
                             qrcodegen_Mask_AUTO, true));
  const int size = qrcodegen_getSize(qr);
  int dark = 0;
  for (int y = 0; y < size; y++)
    for (int x = 0; x < size; x++) dark += qrcodegen_getModule(qr, x, y);
  CHECK_EQ(coveredModules(svg), dark);
  char box[40];
  std::snprintf(box, sizeof(box), "viewBox=\"0 0 %d %d\"", size + 8, size + 8);
  CHECK(std::strstr(svg, box) != nullptr);
}

void test_limits() {
  static char svg[24 * 1024];
  char small[64];
  CHECK_EQ(qrsvg::write("https://github.com/x/y", small, sizeof(small)), 0u);  // out too small
  char longText[400];
  std::memset(longText, 'a', sizeof(longText) - 1);
  longText[sizeof(longText) - 1] = '\0';
  CHECK_EQ(qrsvg::write(longText, svg, sizeof(svg)), 0u);  // too long for version 8
}

}  // namespace

int main() {
  test_matches_the_code();
  test_limits();
  return finish("QR SVG");
}

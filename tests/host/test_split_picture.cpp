// Host test for the split picture's size (src/services/SplitPicture.h); the picture of the day's own
// tests are test_picture.cpp. Run: tests/host/run.sh
#include <cstddef>
#include <cstdint>

#include "src/services/PictureRules.h"
#include "tests/host/check.h"

// Only the constants (the header's functions need the firmware), so they are repeated from there.
namespace splitpicture {
constexpr int WIDTH = 400, HEIGHT = 452;
constexpr size_t BYTES = WIDTH / 8 * HEIGHT;
}  // namespace splitpicture

int main() {
  CHECK(splitpicture::BYTES == 22600);                      // what make_picture.py writes
  CHECK(splitpicture::WIDTH * 2 == picture::WIDTH && splitpicture::HEIGHT == picture::HEIGHT);
  CHECK(picture::BYTES == 45200);                           // picture.bin stays as it is
  return finish("split_picture");
}

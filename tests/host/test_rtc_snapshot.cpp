// Host test for src/core/RtcSnapshot.h: the sleep-memory data saved before a setup restart and put back
// after it, only when the same firmware build wrote it and nothing in it changed. Run: tests/host/run.sh
#include <cstring>
#include <vector>

#include "src/core/RtcSnapshot.h"
#include "tests/host/check.h"

namespace {

std::vector<uint8_t> sample(size_t n) {
  std::vector<uint8_t> v(n);
  for (size_t i = 0; i < n; i++) v[i] = (uint8_t)(i * 7 + 3);
  return v;
}

void test_round_trip() {
  const auto data = sample(4896);
  std::vector<uint8_t> file(rtcsnap::fileSize(data.size()));
  CHECK_EQ(rtcsnap::pack(data.data(), data.size(), 104, file.data(), file.size()), file.size());
  const uint8_t* back = nullptr;
  CHECK(rtcsnap::unpack(file.data(), file.size(), 104, data.size(), &back));
  CHECK(back && std::memcmp(back, data.data(), data.size()) == 0);
}

void test_refused() {
  const auto data = sample(256);
  std::vector<uint8_t> file(rtcsnap::fileSize(data.size()));
  rtcsnap::pack(data.data(), data.size(), 104, file.data(), file.size());
  const uint8_t* back = nullptr;
  CHECK(!rtcsnap::unpack(file.data(), file.size(), 105, data.size(), &back));      // another build
  CHECK(!rtcsnap::unpack(file.data(), file.size(), 104, data.size() + 4, &back));  // another layout
  CHECK(!rtcsnap::unpack(file.data(), file.size() - 1, 104, data.size(), &back));  // cut short
  auto bad = file;
  bad[bad.size() - 1] ^= 0x01;                                                     // one bit changed
  CHECK(!rtcsnap::unpack(bad.data(), bad.size(), 104, data.size(), &back));
  bad = file;
  bad[0] ^= 0xFF;                                                                  // not a snapshot
  CHECK(!rtcsnap::unpack(bad.data(), bad.size(), 104, data.size(), &back));
  CHECK(!rtcsnap::unpack(nullptr, 0, 104, data.size(), &back));
  CHECK_EQ(rtcsnap::pack(data.data(), data.size(), 104, file.data(), file.size() - 1), 0u);  // no room
}

void test_crc() {
  CHECK_EQ(rtcsnap::crc32(reinterpret_cast<const uint8_t*>("123456789"), 9), 0xCBF43926u);  // CRC-32 check value
}

}  // namespace

int main() {
  test_round_trip();
  test_refused();
  test_crc();
  return finish("rtc snapshot");
}

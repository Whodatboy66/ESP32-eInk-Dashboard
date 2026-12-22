#pragma once
// The sleep-memory data (RTC_DATA_ATTR: the data store, the services' states, the screen state) survives
// deep sleep but not a restart. Saving a setting restarts the device back into edit mode; without a
// copy, every box would then be empty until the next download. The copy is written to flash just
// before such a restart and put back right after it, only when the same firmware build wrote it and
// its checksum matches. Plain C++, tested on the PC (tests/host/test_rtc_snapshot.cpp).
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace rtcsnap {

constexpr uint32_t MAGIC = 0x52544353u;  // "RTCS"
constexpr const char* FILE_PATH = "/rtc.bin";

struct Header {
  uint32_t magic;
  uint32_t build;  // FW_BUILD that wrote it: another firmware may lay the memory out differently
  uint32_t size;
  uint32_t crc;
};

inline uint32_t crc32(const uint8_t* data, size_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (size_t i = 0; i < n; i++) {
    c ^= data[i];
    for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

inline size_t fileSize(size_t dataSize) { return sizeof(Header) + dataSize; }

// Header and data into out; returns the length, 0 if out is too small.
inline size_t pack(const uint8_t* data, size_t n, uint32_t build, uint8_t* out, size_t cap) {
  if (cap < fileSize(n)) return 0;
  const Header h{MAGIC, build, (uint32_t)n, crc32(data, n)};
  std::memcpy(out, &h, sizeof(h));
  std::memcpy(out + sizeof(h), data, n);
  return fileSize(n);
}

// True (and *data points into buf) when buf is a whole snapshot of this build and this size.
inline bool unpack(const uint8_t* buf, size_t len, uint32_t build, size_t expectedSize, const uint8_t** data) {
  if (!buf || len != fileSize(expectedSize)) return false;
  Header h;
  std::memcpy(&h, buf, sizeof(h));
  if (h.magic != MAGIC || h.build != build || h.size != expectedSize) return false;
  if (crc32(buf + sizeof(h), expectedSize) != h.crc) return false;
  *data = buf + sizeof(h);
  return true;
}

}  // namespace rtcsnap

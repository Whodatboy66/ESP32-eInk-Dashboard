// The split picture's download (see SplitPicture.h). The drawing is in widgets/SplitPictureView.cpp.
#include "SplitPicture.h"

#include <cstdio>
#include <cstring>

#include <LittleFS.h>

#include "../../app.h"
#include "../core/Logger.h"
#include "../personal/UserStore.h"
#include "../update/UpdateClient.h"

namespace {
constexpr const char* BASE = "https://github.com/" OTA_REPO "/releases/download/picture/";
constexpr const char* CACHE_FILE = "/split.bin";
constexpr const char* CACHE_TMP = "/split.bin.tmp";
constexpr uint32_t CACHE_MAGIC = 0x53504C31;  // "SPL1"
struct CacheHeader {
  uint32_t magic;
  uint32_t bytes;
  picture::Meta meta;
};

// Whole header plus bitmap, or false if missing / wrong size / corrupt.
bool readCache(File& f, uint8_t* buf, picture::Meta* meta) {
  CacheHeader hdr{};
  if (f.read(reinterpret_cast<uint8_t*>(&hdr), sizeof(hdr)) != sizeof(hdr) ||
      hdr.magic != CACHE_MAGIC || hdr.bytes != splitpicture::BYTES)
    return false;
  if (f.read(buf, splitpicture::BYTES) != splitpicture::BYTES) return false;
  if (meta) *meta = hdr.meta;
  return true;
}
}  // namespace

bool fetchSplitPicture(uint8_t* buf, picture::Meta& meta) {
  char url[160];
  char json[512];
  size_t len = 0;
  snprintf(url, sizeof(url), "%spicture.json", BASE);
  int code = ota::downloadFile(url, reinterpret_cast<uint8_t*>(json), sizeof(json) - 1, &len);
  if (code != 200) {
    logPrintf("[SplitPicture] picture.json: HTTP %d\n", code);
    return false;
  }
  json[len] = '\0';
  if (!picture::parseMeta(json, meta)) {
    logPrintln("[SplitPicture] picture.json unreadable");
    return false;
  }
  snprintf(url, sizeof(url), "%spicture-split.bin", BASE);
  code = ota::downloadFile(url, buf, splitpicture::BYTES, &len);
  if (code != 200 || len != splitpicture::BYTES) {
    logPrintf("[SplitPicture] picture-split.bin: HTTP %d, %u bytes\n", code, (unsigned)len);
    return false;
  }
  logPrintf("[SplitPicture] %s (%s)\n", meta.title, meta.date);
  return true;
}

bool loadCachedSplitPicture(uint8_t* buf, picture::Meta& meta) {
  if (!userStorageReady() || !LittleFS.exists(CACHE_FILE)) return false;
  File f = LittleFS.open(CACHE_FILE, "r");
  if (!f) return false;
  const bool ok = readCache(f, buf, &meta);
  f.close();
  return ok;
}

bool saveCachedSplitPicture(const uint8_t* buf, const picture::Meta& meta) {
  if (!userStorageReady()) return false;
  // The picture changes once a day, but we download it every hour: don't rewrite identical flash.
  if (LittleFS.exists(CACHE_FILE)) {
    File cur = LittleFS.open(CACHE_FILE, "r");
    if (cur) {
      CacheHeader hdr{};
      bool same = cur.read(reinterpret_cast<uint8_t*>(&hdr), sizeof(hdr)) == sizeof(hdr) &&
                  hdr.magic == CACHE_MAGIC && hdr.bytes == splitpicture::BYTES &&
                  std::memcmp(&hdr.meta, &meta, sizeof(meta)) == 0;
      uint8_t chunk[256];
      for (size_t off = 0; same && off < splitpicture::BYTES; off += sizeof(chunk)) {
        const size_t n = sizeof(chunk) < splitpicture::BYTES - off ? sizeof(chunk) : splitpicture::BYTES - off;
        if (cur.read(chunk, n) != n || std::memcmp(chunk, buf + off, n) != 0) same = false;
      }
      cur.close();
      if (same) return true;
    }
  }
  LittleFS.remove(CACHE_TMP);
  File f = LittleFS.open(CACHE_TMP, "w");
  if (!f) return false;
  const CacheHeader hdr{CACHE_MAGIC, static_cast<uint32_t>(splitpicture::BYTES), meta};
  bool ok = f.write(reinterpret_cast<const uint8_t*>(&hdr), sizeof(hdr)) == sizeof(hdr) &&
            f.write(buf, splitpicture::BYTES) == splitpicture::BYTES;
  f.close();
  if (!ok) {
    LittleFS.remove(CACHE_TMP);
    return false;
  }
  LittleFS.remove(CACHE_FILE);
  return LittleFS.rename(CACHE_TMP, CACHE_FILE);
}

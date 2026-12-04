// The picture of the day (stage 8 part D): two files from the "picture" pre-release (made daily by
// .github/workflows/picture.yml), read with the update client's GitHub download.
#include "Picture.h"

#include <cstdio>

#include "../../app.h"
#include "../core/Logger.h"
#include "../update/UpdateClient.h"

namespace {
constexpr const char* BASE = "https://github.com/" OTA_REPO "/releases/download/picture/";
}  // namespace

bool fetchPicture(uint8_t* buf, picture::Meta& meta) {
  char url[160];
  char json[512];
  size_t len = 0;
  snprintf(url, sizeof(url), "%spicture.json", BASE);
  int code = ota::downloadFile(url, reinterpret_cast<uint8_t*>(json), sizeof(json) - 1, &len);
  if (code != 200) {
    logPrintf("[Picture] picture.json: HTTP %d\n", code);
    return false;
  }
  json[len] = '\0';
  if (!picture::parseMeta(json, meta)) {
    logPrintln("[Picture] picture.json unreadable");
    return false;
  }
  snprintf(url, sizeof(url), "%spicture.bin", BASE);
  code = ota::downloadFile(url, buf, picture::BYTES, &len);
  if (code != 200 || len != picture::BYTES) {
    logPrintf("[Picture] picture.bin: HTTP %d, %u bytes\n", code, (unsigned)len);
    return false;
  }
  logPrintf("[Picture] %s (%s)\n", meta.title, meta.date);
  return true;
}

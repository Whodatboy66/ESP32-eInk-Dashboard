// The split picture's download (see SplitPicture.h). The drawing is in widgets/SplitPictureView.cpp.
#include "SplitPicture.h"

#include <cstdio>

#include "../../app.h"
#include "../core/Logger.h"
#include "../update/UpdateClient.h"

namespace {
constexpr const char* BASE = "https://github.com/" OTA_REPO "/releases/download/picture/";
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

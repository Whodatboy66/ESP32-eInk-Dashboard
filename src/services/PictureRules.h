#pragma once
// The picture of the day (stage 8 part D): when it is loaded and its title and artist. Plain C++ with
// ArduinoJson, tested on the PC (tests/host/test_picture.cpp); the download is Picture.cpp, the
// picture itself comes from .github/workflows/picture.yml (tools/picture/make_picture.py).
#include <ArduinoJson.h>

#include <cstdio>
#include <ctime>

namespace picture {

constexpr int WIDTH = 800, HEIGHT = 452;
constexpr size_t BYTES = WIDTH / 8 * HEIGHT;  // 45,200: 1 bit, rows of 100 bytes, 1 = black
constexpr int NEW_FROM_MIN = 6 * 60;          // a new day's picture from 06:00 (published ~04:40)
constexpr time_t RETRY_S = 60 * 60;           // after a failed download

struct Meta {
  char title[81] = "";
  char artist[81] = "";
  char date[12] = "";
};

// Due: never loaded, or a new local day from NEW_FROM_MIN, and not waiting for a retry.
inline bool pictureDue(long today, long loadedDay, int minuteOfDay, time_t now, time_t retryAt) {
  if (today <= 0 || minuteOfDay < 0) return false;
  if (retryAt && now < retryAt) return false;
  if (loadedDay == 0) return true;
  return today > loadedDay && minuteOfDay >= NEW_FROM_MIN;
}

inline bool parseMeta(const char* json, Meta& m) {
  m = Meta();
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc.is<JsonObject>()) return false;
  std::snprintf(m.title, sizeof(m.title), "%s", doc["title"] | "");
  std::snprintf(m.artist, sizeof(m.artist), "%s", doc["artist"] | "");
  std::snprintf(m.date, sizeof(m.date), "%s", doc["date"] | "");
  return true;
}

}  // namespace picture

#pragma once
// The countdown box: up to 3 entries (a name and a date) typed into the app, stored with the
// personal data (/countdowns.json): "Noch 12 Tage bis Urlaub", the day before "Morgen: Urlaub", on the day "Heute: Urlaub!", gone the day after. Plain
// C++, tested on the PC (tests/host/test_countdowns.cpp).
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>

#include "../i18n/Strings.h"
#include "PersonalText.h"

namespace personal {

constexpr int MAX_COUNTDOWNS = 3;
constexpr size_t COUNTDOWN_CHARS = 30;
constexpr size_t COUNTDOWN_BYTES = 3 * COUNTDOWN_CHARS + 1;  // umlauts 2 bytes, € 3

struct Countdown {
  char name[COUNTDOWN_BYTES] = "";
  Date date;
};

struct CountdownList {
  int count = 0;
  Countdown items[MAX_COUNTDOWNS];
};

// {"countdowns": [{"name": "Urlaub", "date": "2026-12-24"}, …]}: names 1-30 characters (characters the
// screen can't show are left out, as for tasks), a valid date, at most 3. err: why not (screen language).
// removed (optional): the characters left out because the screen can't show them, for the API answer.
inline bool parseCountdowns(const char* json, size_t len, CountdownList& out, char* err, size_t errCap,
                            bool (*hasGlyph)(uint32_t) = nullptr, i18n::Lang lang = i18n::Lang::En,
                            char* removed = nullptr, size_t removedCap = 0) {
  out = CountdownList();
  if (err && errCap) err[0] = '\0';
  if (removed && removedCap) removed[0] = '\0';
  auto fail = [&](i18n::S s, const char* name) {
    if (err) std::snprintf(err, errCap, i18n::text(s, lang), name);
    out = CountdownList();
    return false;
  };
  JsonDocument doc;
  if (deserializeJson(doc, json, len) || !doc["countdowns"].is<JsonArrayConst>()) return fail(i18n::S::CdUnreadable, "");
  JsonArrayConst arr = doc["countdowns"].as<JsonArrayConst>();
  if (arr.size() > static_cast<size_t>(MAX_COUNTDOWNS)) return fail(i18n::S::CdTooMany, "");
  for (JsonObjectConst o : arr) {
    Countdown& c = out.items[out.count];
    char raw[COUNTDOWN_BYTES * 2];
    const bool fits = copyChars(raw, sizeof(raw), o["name"] | "", COUNTDOWN_CHARS + 1);
    if (hasGlyph) {
      char gone[COUNTDOWN_BYTES * 2];
      filterText(raw, hasGlyph, false, gone, sizeof(gone));
      // Into removed: each character once, only whole ones that fit (never half an emoji).
      for (const char* g = gone; removed && *g;) {
        int len;
        utf8Decode(g, &len);
        if (len < 1) len = 1;
        char one[5] = {};
        std::memcpy(one, g, (size_t)len);
        const size_t n = std::strlen(removed);
        if (!std::strstr(removed, one) && n + (size_t)len < removedCap) std::memcpy(removed + n, one, (size_t)len + 1);
        g += len;
      }
    }
    trimSpaces(raw);
    if (!raw[0] || !fits || utf8Count(raw) > COUNTDOWN_CHARS) return fail(i18n::S::CdBadName, raw);
    copyChars(c.name, sizeof(c.name), raw, COUNTDOWN_CHARS);
    const char* date = o["date"] | "";
    if (!*date || !parseIsoDate(date, c.date) || !c.date.valid()) return fail(i18n::S::CdBadDate, c.name);
    out.count++;
  }
  return true;
}

// Writes the list as JSON; returns the length (0 if it doesn't fit).
inline size_t writeCountdowns(const CountdownList& list, char* out, size_t cap) {
  JsonDocument doc;
  JsonArray arr = doc["countdowns"].to<JsonArray>();
  for (int i = 0; i < list.count; i++) {
    JsonObject o = arr.add<JsonObject>();
    o["name"] = list.items[i].name;
    char d[11];
    formatIsoDate(list.items[i].date, d, sizeof(d));
    o["date"] = d;
  }
  if (measureJson(doc) + 1 > cap) return 0;
  return serializeJson(doc, out, cap);
}

// The entry's line for today; false once its day is over (the box leaves it out).
inline bool countdownText(const Countdown& c, const Date& today, i18n::Lang lang, char* out, size_t cap) {
  const long days = dayNumber(c.date) - dayNumber(today);
  if (days < 0) return false;
  if (days == 0) std::snprintf(out, cap, i18n::text(i18n::S::CdToday, lang), c.name);
  else if (days == 1) std::snprintf(out, cap, i18n::text(i18n::S::CdTomorrow, lang), c.name);
  else std::snprintf(out, cap, i18n::text(i18n::S::CdDays, lang), (int)days, c.name);
  return true;
}

}  // namespace personal

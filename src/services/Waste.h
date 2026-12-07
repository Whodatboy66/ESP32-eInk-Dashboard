#pragma once
// The waste collection box (stage 10 step C, docs/plans/STAGE10_COMPLETE.md): the town's pickup
// calendar (an iCal link, e.g. abfall.io's export), the next pickups with the kind of bin, and the
// "Morgen: Gelbe Tonne" note in the status bar from 18:00 the day before. Plain C++, tested on the PC
// (tests/host/test_waste.cpp); Waste.cpp downloads, Widgets draw.
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../core/CivilDate.h"
#include "../core/SortedInsert.h"
#include "../i18n/Strings.h"

namespace waste {

enum class Kind : uint8_t { Rest, Bio, Paper, Yellow, Glass, Other };

constexpr int MAX_PICKUPS = 8;
constexpr unsigned TITLE_MAX = 24;  // the town's own name, for the kinds it isn't one of the five

struct Pickup {
  long day = 0;  // personal::dayNumber (days since 1970-01-01)
  Kind kind = Kind::Other;
  char title[TITLE_MAX] = "";
};

struct List {  // kept in RTC memory between wakes
  uint8_t count = 0;
  Pickup p[MAX_PICKUPS];
};

// The kind of bin from a pickup's title, in the towns' usual words (any case).
inline Kind kindOf(const char* title) {
  char low[64];
  size_t n = 0;
  for (; title && title[n] && n + 1 < sizeof(low); n++) low[n] = (char)std::tolower((unsigned char)title[n]);
  low[n] = '\0';
  auto has = [&](const char* w) { return std::strstr(low, w) != nullptr; };
  if (has("gelb") || has("wertstoff") || has("verpack")) return Kind::Yellow;
  if (has("bio")) return Kind::Bio;
  if (has("papier") || has("pappe") || has("blaue")) return Kind::Paper;
  if (has("glas")) return Kind::Glass;
  if (has("rest")) return Kind::Rest;
  return Kind::Other;
}

// Adds a pickup (from today on; the same day and title once), sorted by day, the nearest MAX_PICKUPS.
inline void add(List& l, long day, const char* title, long today) {
  if (day < today) return;
  for (int i = 0; i < l.count; i++)
    if (l.p[i].day == day && !std::strncmp(l.p[i].title, title ? title : "", TITLE_MAX - 1)) return;
  Pickup p;
  p.day = day;
  p.kind = kindOf(title);
  std::snprintf(p.title, sizeof(p.title), "%s", title ? title : "");
  l.count = (uint8_t)sortedInsert(l.p, l.count, MAX_PICKUPS, p, [](const Pickup& a, const Pickup& b) { return a.day < b.day; });
}

// abfall.io's export links carry the year: "timeperiod=YYYYMMDD-YYYYMMDD". Written into out with today
// until a year from today, so the link never goes stale; true if there was such a part (out = the link
// as it is otherwise).
inline bool withPeriod(const char* url, int y, int m, int d, char* out, size_t cap) {
  std::snprintf(out, cap, "%s", url);
  const char* key = std::strstr(url, "timeperiod=");
  if (!key) return false;
  const char* v = key + 11;
  for (int i = 0; i < 17; i++)
    if (i == 8 ? v[i] != '-' : !std::isdigit((unsigned char)v[i])) return false;
  const long from = civil::daysFromCivil(y, m, d);
  int y2 = y + 1, m2 = m, d2 = d;
  if (m == 2 && d == 29) civil::civilFromDays(from + 366, y2, m2, d2);  // a leap day: the day after
  char period[18];
  std::snprintf(period, sizeof(period), "%04d%02d%02d-%04d%02d%02d", y, m, d, y2, m2, d2);
  std::snprintf(out, cap, "%.*s%s%s", (int)(v - url), url, period, v + 17);
  return true;
}

inline i18n::S kindText(Kind k) {
  switch (k) {
    case Kind::Rest: return i18n::S::WasteRest;
    case Kind::Bio: return i18n::S::WasteBio;
    case Kind::Paper: return i18n::S::WastePaper;
    case Kind::Yellow: return i18n::S::WasteYellow;
    case Kind::Glass: return i18n::S::WasteGlass;
    default: return i18n::S::Count;
  }
}

// What a pickup is called on the screen: the kind in the screen language, else the town's title.
inline const char* nameOf(const Pickup& p, i18n::Lang lang) {
  return p.kind == Kind::Other ? p.title : i18n::text(kindText(p.kind), lang);
}

// "Morgen: Gelbe Tonne, Papier" from 18:00 the day before a pickup; "" otherwise.
inline void tomorrowNote(const List& l, long today, int minuteOfDay, i18n::Lang lang, char* out, size_t cap) {
  if (cap) out[0] = '\0';
  if (minuteOfDay < 18 * 60) return;
  char names[80] = "";  // two or three titles of up to 23 bytes
  for (int i = 0; i < l.count; i++) {
    if (l.p[i].day != today + 1) continue;
    const size_t n = std::strlen(names);
    std::snprintf(names + n, sizeof(names) - n, "%s%s", n ? ", " : "", nameOf(l.p[i], lang));
  }
  if (names[0]) std::snprintf(out, cap, i18n::text(i18n::S::WasteTomorrow, lang), names);
}

}  // namespace waste

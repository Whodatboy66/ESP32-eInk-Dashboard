#pragma once
// Profiles (stage 9 part A, docs/plans/STAGE9_PROFILES_GIFT_HELP.md): a profile is the look of the
// dashboard (layouts, screens, which boxes are on, sleep screen, picture of the day); everything else
// stays device-wide. Built-in profiles in flash, up to 5 own ones in /profiles.json. Plain C++,
// tested on the PC (tests/host/test_profiles.cpp); ProfileStore.cpp moves looks to and from the settings.
#include <ArduinoJson.h>

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "../i18n/Strings.h"
#include "../layout/BoxLayout.h"
#include "../layout/LayoutEngine.h"
#include "../layout/Templates.h"
#include "Screens.h"
#include "../personal/PersonalText.h"

namespace profiles {

// The sizes of the settings in app.h (checked there by static_assert).
constexpr unsigned TPL_MAX = 16, BOXES_MAX = 200, WINDOWS_MAX = 48, SCREEN_NAME_MAX = 21;
constexpr int MAX_OWN = 5;
constexpr int NAME_CHARS = 24;      // characters of a profile's name
constexpr unsigned PROFILE_NAME_MAX = 80;   // its bytes (UTF-8) + 1
constexpr unsigned FILE_MAX = 6144; // /profiles.json at most
constexpr int OWN_ID_BASE = 11;     // own profiles: ids 11-15; built-in 1-5; 0 = none
using layouts::ALL_WIDGETS;  // every widget on

struct Look {
  char tpl[TPL_MAX] = "";           // layout_template ("planner", or "custom": boxes)
  char boxes[BOXES_MAX] = "";       // layout_boxes
  uint16_t show = ALL_WIDGETS;      // widget_show_mask
  uint8_t count = 1;                // screen_count
  char scr[3][BOXES_MAX] = {};      // screen_layout: screens 2-4
  char win[WINDOWS_MAX] = "";       // screen_windows
  char names[4][SCREEN_NAME_MAX] = {};  // screen_names
  bool sleep = true;                // sleep_on
  bool pic = true;                  // picture_on
};

struct Own {
  char name[PROFILE_NAME_MAX] = "";
  Look look;
};

struct OwnList {
  int count = 0;
  Own p[MAX_OWN];
};

struct Builtin {
  int id;
  i18n::S name;
  Look look;
};

// The ready-made profiles, grown from the layouts the dashboard had before (every widget on, the
// sleep screen and the picture of the day on: GIFT_EDITION.md).
inline const Builtin BUILTINS[] = {
    {1, i18n::S::ProfFamily, {"planner", "", ALL_WIDGETS, 2, {"privacy", "", ""}, "", {"", "Privat", "", ""}, true, true}},
    {2, i18n::S::ProfPersonal, {"personal", "", ALL_WIDGETS, 1, {}, "", {}, true, true}},
    {3, i18n::S::ProfDesk, {"custom", "v1;sb0;0,0,4,2,clock;0,2,4,1,weather", ALL_WIDGETS, 1, {}, "", {}, true, true}},
    {4, i18n::S::ProfTech, {"technical", "", ALL_WIDGETS, 1, {}, "", {}, true, true}},
    {5, i18n::S::ProfClassic, {"classic", "", ALL_WIDGETS, 1, {}, "", {}, true, true}},
};
constexpr int BUILTIN_COUNT = sizeof(BUILTINS) / sizeof(BUILTINS[0]);

inline const Builtin* builtinById(int id) {
  for (const Builtin& b : BUILTINS)
    if (b.id == id) return &b;
  return nullptr;
}
inline int ownId(int index) { return OWN_ID_BASE + index; }
inline int ownIndex(int id) { return id >= OWN_ID_BASE && id < OWN_ID_BASE + MAX_OWN ? id - OWN_ID_BASE : -1; }

// FNV-1a over every field in a fixed order, each closed by a byte no text holds: the "(geändert)"
// check compares the current look with the one applied or saved last.
inline uint32_t lookHash(const Look& l) {
  uint32_t h = 2166136261u;
  auto byte = [&](uint8_t b) { h = (h ^ b) * 16777619u; };
  auto text = [&](const char* s) {
    for (; *s; s++) byte((uint8_t)*s);
    byte(0x1F);
  };
  text(l.tpl);
  text(l.boxes);
  byte(l.show & 0xFF);
  byte(l.show >> 8);
  byte(l.count);
  for (const auto& s : l.scr) text(s);
  text(l.win);
  for (const auto& n : l.names) text(n);
  byte(l.sleep);
  byte(l.pic);
  return h;
}

// A profile's name: 1-24 characters, not only spaces, each one the screen font has.
inline bool validName(const char* name, bool (*fontHas)(uint32_t)) {
  if (!name || std::strlen(name) >= PROFILE_NAME_MAX) return false;
  int chars = 0;
  bool visible = false;
  for (const char* s = name; *s;) {
    int len;
    const uint32_t cp = personal::utf8Decode(s, &len);
    if (!fontHas(cp)) return false;
    if (cp != ' ') visible = true;
    chars++;
    s += len;
  }
  return chars >= 1 && chars <= NAME_CHARS && visible;
}

inline void copyText(char* out, size_t cap, JsonVariantConst v) { std::snprintf(out, cap, "%s", v | ""); }

// Empties a look / a list in place. Build 100: "l = Look()" and "list = OwnList()" built a 1 KB / 5 KB
// empty copy on the stack; the web server's 8 KB loop task overflowed on every profile action.
inline void resetLook(Look& l) {
  l.tpl[0] = l.boxes[0] = l.win[0] = '\0';
  for (auto& s : l.scr) s[0] = '\0';
  for (auto& n : l.names) n[0] = '\0';
  l.show = ALL_WIDGETS;
  l.count = 1;
  l.sleep = l.pic = true;
}
inline void clearList(OwnList& list) {
  list.count = 0;
  for (Own& p : list.p) {
    p.name[0] = '\0';
    resetLook(p.look);
  }
}

// A look in JSON ({"tpl","boxes","show","n","scr":[3],"win","names":[4],"sleep","pic"}): /profiles.json
// and the export (stage 10). Missing fields: the defaults; over-long strings are cut.
inline void readLook(JsonObjectConst o, Look& l) {
  copyText(l.tpl, sizeof(l.tpl), o["tpl"]);
  copyText(l.boxes, sizeof(l.boxes), o["boxes"]);
  l.show = o["show"] | ALL_WIDGETS;
  const int n = o["n"] | 1;
  l.count = (uint8_t)(n >= 1 && n <= 4 ? n : 1);
  for (int i = 0; i < 3; i++) copyText(l.scr[i], sizeof(l.scr[i]), o["scr"][i]);
  copyText(l.win, sizeof(l.win), o["win"]);
  for (int i = 0; i < 4; i++) copyText(l.names[i], sizeof(l.names[i]), o["names"][i]);
  l.sleep = o["sleep"] | true;
  l.pic = o["pic"] | true;
}
inline void writeLook(JsonObject o, const Look& l) {
  o["tpl"] = l.tpl;
  o["boxes"] = l.boxes;
  o["show"] = l.show;
  o["n"] = l.count;
  JsonArray scr = o["scr"].to<JsonArray>();
  for (const auto& s : l.scr) scr.add(s);
  o["win"] = l.win;
  JsonArray names = o["names"].to<JsonArray>();
  for (const auto& n : l.names) names.add(n);
  o["sleep"] = l.sleep;
  o["pic"] = l.pic;
}

// A look that loads as it is (stage 10: an imported one is checked first): a known template or valid
// boxes, each further screen privacy / a template / valid boxes (or empty), valid windows that don't
// overlap.
inline bool validLayout(const char* v, bool emptyOk) {
  layouts::BoxLayout box;
  if (!v[0]) return emptyOk;
  if (!std::strcmp(v, "privacy") || !std::strcmp(v, "sleep")) return emptyOk;  // screens 2-4 only
  if (!std::strncmp(v, "v1;", 3)) return layouts::parseBoxes(v, box) && layouts::validateBoxes(box) == layouts::BoxError::None;
  return !std::strcmp(layouts::templateByKey(v).key, v);
}
inline bool validLook(const Look& l) {
  layouts::BoxLayout box;
  const bool first = !std::strcmp(l.tpl, "custom")
                         ? layouts::parseBoxes(l.boxes, box) && layouts::validateBoxes(box) == layouts::BoxError::None
                         : !std::strcmp(layouts::templateByKey(l.tpl).key, l.tpl);
  if (!first || l.count < 1 || l.count > screens::MAX_SCREENS) return false;
  for (int s = 0; s + 1 < l.count; s++)
    if (!validLayout(l.scr[s], true)) return false;
  screens::Window w[screens::MAX_SCREENS];
  const char* p = l.win;
  for (int i = 0; i < screens::MAX_SCREENS; i++) {
    char part[16];
    int n = 0;
    while (*p && *p != ';' && n < 15) part[n++] = *p++;
    part[n] = '\0';
    if (*p && *p != ';') return false;  // a part too long
    if (*p == ';') p++;
    if (!screens::parseWindow(part, w[i])) return false;
  }
  return !screens::windowsOverlap(w, l.count);
}

// /profiles.json: {"v":1,"own":[{"name","tpl","boxes","show","n","scr":[3],"win","names":[4],"sleep","pic"}]}.
// False (and an empty list) for a broken file or another version.
inline bool readOwn(const char* json, OwnList& out) {
  clearList(out);
  if (!json || !*json) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json) || doc["v"] != 1 || !doc["own"].is<JsonArrayConst>()) return false;
  for (JsonObjectConst o : doc["own"].as<JsonArrayConst>()) {
    if (out.count >= MAX_OWN) break;
    Own& p = out.p[out.count++];
    copyText(p.name, sizeof(p.name), o["name"]);
    readLook(o, p.look);
  }
  return true;
}

// Writes the list as JSON into out; returns its length, 0 if it doesn't fit.
inline size_t writeOwn(const OwnList& list, char* out, size_t cap) {
  JsonDocument doc;
  doc["v"] = 1;
  JsonArray arr = doc["own"].to<JsonArray>();
  for (int k = 0; k < list.count && k < MAX_OWN; k++) {
    const Own& p = list.p[k];
    JsonObject o = arr.add<JsonObject>();
    o["name"] = p.name;
    writeLook(o, p.look);
  }
  if (measureJson(doc) >= cap) return 0;
  return serializeJson(doc, out, cap);
}

}  // namespace profiles

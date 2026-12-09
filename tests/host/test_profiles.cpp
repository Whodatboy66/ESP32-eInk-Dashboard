// Host test for src/core/Profiles.h (stage 9 part A): the look a profile holds, its hash ("geändert"),
// the own profiles' file, names, and the built-in profiles. Run: tests/host/run.sh
#include <cstring>
#include <string>

#include "src/core/Profiles.h"
#include "src/core/Screens.h"
#include "src/layout/BoxLayout.h"
#include "src/layout/Templates.h"
#include "tests/host/check.h"

using namespace profiles;

namespace {

Look sample() {
  Look l;
  std::snprintf(l.tpl, sizeof(l.tpl), "custom");
  std::snprintf(l.boxes, sizeof(l.boxes), "v1;sb1;0,0,2,1,clock;2,0,2,1,weather;0,1,4,2,agenda");
  l.show = 0x07FF;
  l.count = 2;
  std::snprintf(l.scr[0], sizeof(l.scr[0]), "privacy");
  std::snprintf(l.win, sizeof(l.win), "06:00-09:00;;;");
  std::snprintf(l.names[1], sizeof(l.names[1]), "Privat");
  l.sleep = true;
  l.pic = false;
  return l;
}

void test_hash() {
  const Look a = sample();
  Look b = sample();
  CHECK_EQ(lookHash(a), lookHash(b));
  b.sleep = false;
  CHECK(lookHash(a) != lookHash(b));
  b = sample();
  b.count = 1;
  CHECK(lookHash(a) != lookHash(b));
  b = sample();
  std::snprintf(b.names[1], sizeof(b.names[1]), "Privat2");
  CHECK(lookHash(a) != lookHash(b));
  b = sample();
  std::snprintf(b.scr[2], sizeof(b.scr[2]), "planner");  // a screen past the count still counts
  CHECK(lookHash(a) != lookHash(b));
  // Fields that end where the next starts must not run together ("ab" + "c" vs "a" + "bc").
  Look c = sample(), d = sample();
  std::snprintf(c.tpl, sizeof(c.tpl), "ab");
  std::snprintf(c.boxes, sizeof(c.boxes), "c");
  std::snprintf(d.tpl, sizeof(d.tpl), "a");
  std::snprintf(d.boxes, sizeof(d.boxes), "bc");
  CHECK(lookHash(c) != lookHash(d));
}

void test_file_round_trip() {
  OwnList list;
  list.count = 2;
  std::snprintf(list.p[0].name, sizeof(list.p[0].name), "Küche \"abends\"");
  list.p[0].look = sample();
  std::snprintf(list.p[1].name, sizeof(list.p[1].name), "Büro");
  std::snprintf(list.p[1].look.tpl, sizeof(list.p[1].look.tpl), "technical");
  static char buf[FILE_MAX];
  const size_t n = writeOwn(list, buf, sizeof(buf));
  CHECK(n > 0 && n < sizeof(buf));
  OwnList back;
  CHECK(readOwn(buf, back));
  CHECK_EQ(back.count, 2);
  CHECK_STR(back.p[0].name, "Küche \"abends\"");
  CHECK_EQ(lookHash(back.p[0].look), lookHash(list.p[0].look));
  CHECK_STR(back.p[1].name, "Büro");
  CHECK_STR(back.p[1].look.tpl, "technical");
  CHECK_EQ(lookHash(back.p[1].look), lookHash(list.p[1].look));
}

// Build 100: looks and lists are emptied in place (no big copies on the device's stack); reading into a
// filled-in look still gives every missing field its default, and a filled list reads as the file says.
void test_reuse_in_place() {
  Look l = sample();
  JsonDocument doc;
  deserializeJson(doc, "{\"tpl\":\"planner\"}");
  readLook(doc.as<JsonObjectConst>(), l);
  Look fresh;
  std::snprintf(fresh.tpl, sizeof(fresh.tpl), "planner");
  CHECK_STR(l.tpl, "planner");
  CHECK_STR(l.boxes, "");
  CHECK_STR(l.scr[0], "");
  CHECK_STR(l.win, "");
  CHECK_STR(l.names[1], "");
  CHECK_EQ(l.show, ALL_WIDGETS);
  CHECK_EQ(l.count, 1);
  CHECK(l.sleep && l.pic);
  CHECK_EQ(lookHash(l), lookHash(fresh));

  static OwnList list;
  list.count = MAX_OWN;
  for (Own& p : list.p) {
    std::snprintf(p.name, sizeof(p.name), "alt");
    p.look = sample();
  }
  clearList(list);
  CHECK_EQ(list.count, 0);
  CHECK_STR(list.p[4].name, "");
  CHECK_EQ(lookHash(list.p[4].look), lookHash(Look()));
  list.count = 3;
  CHECK(readOwn("{\"v\":1,\"own\":[{\"name\":\"Neu\",\"tpl\":\"minimal\"}]}", list));
  CHECK_EQ(list.count, 1);
  CHECK_STR(list.p[0].name, "Neu");
  CHECK_STR(list.p[0].look.tpl, "minimal");
  CHECK_EQ(list.p[0].look.count, 1);
  CHECK_STR(list.p[1].name, "");
}

void test_file_broken() {
  OwnList l;
  CHECK(!readOwn("", l) && l.count == 0);
  CHECK(!readOwn("not json", l) && l.count == 0);
  CHECK(!readOwn("{\"v\":2,\"own\":[{\"name\":\"X\"}]}", l) && l.count == 0);  // a newer format
  CHECK(!readOwn("{\"v\":1,\"own\":5}", l) && l.count == 0);
  // Over-long strings are cut, never overflow; more than MAX_OWN entries: the first MAX_OWN.
  std::string big = "{\"v\":1,\"own\":[";
  for (int i = 0; i < 7; i++) {
    if (i) big += ",";
    big += "{\"name\":\"P" + std::to_string(i) + "\",\"tpl\":\"" + std::string(100, 'x') + "\",\"names\":[\"" +
           std::string(100, 'n') + "\"]}";
  }
  big += "]}";
  CHECK(readOwn(big.c_str(), l));
  CHECK_EQ(l.count, MAX_OWN);
  CHECK_STR(l.p[4].name, "P4");
  CHECK_EQ((int)std::strlen(l.p[0].look.tpl), (int)sizeof(l.p[0].look.tpl) - 1);
  CHECK_EQ((int)std::strlen(l.p[0].look.names[0]), (int)sizeof(l.p[0].look.names[0]) - 1);
  // Missing fields: the defaults (one screen, everything on, picture on, sleep screen on).
  CHECK(readOwn("{\"v\":1,\"own\":[{\"name\":\"A\",\"tpl\":\"planner\"}]}", l));
  CHECK(l.count == 1 && l.p[0].look.count == 1 && l.p[0].look.show == ALL_WIDGETS && l.p[0].look.pic &&
        l.p[0].look.sleep);
}

bool fontLacksSnowman(uint32_t cp) { return cp != 0x2603; }

void test_names() {
  CHECK(validName("Küche", fontLacksSnowman));
  CHECK(!validName("", fontLacksSnowman));
  CHECK(!validName("   ", fontLacksSnowman));
  CHECK(validName("äöüäöüäöüäöüäöüäöüäöüäöü", fontLacksSnowman));    // 24 characters
  CHECK(!validName("äöüäöüäöüäöüäöüäöüäöüäöüx", fontLacksSnowman));  // 25
  CHECK(!validName("Schnee \xE2\x98\x83", fontLacksSnowman));       // a character the screen can't show
}

void test_ids() {
  CHECK_EQ(ownId(0), 11);
  CHECK_EQ(ownIndex(15), 4);
  CHECK_EQ(ownIndex(3), -1);
  CHECK_EQ(ownIndex(16), -1);
  CHECK(builtinById(1) != nullptr && builtinById(5) != nullptr);
  CHECK(builtinById(0) == nullptr && builtinById(6) == nullptr && builtinById(11) == nullptr);
}

// Stage 10 (import): a look in JSON and back; validLook refuses a look that wouldn't load.
void test_look_json_and_valid() {
  JsonDocument doc;
  writeLook(doc.to<JsonObject>(), sample());
  Look back;
  readLook(doc.as<JsonObjectConst>(), back);
  CHECK_EQ(lookHash(back), lookHash(sample()));
  CHECK(validLook(sample()));
  for (const Builtin& b : BUILTINS) CHECK(validLook(b.look));
  Look bad = sample();
  std::snprintf(bad.tpl, sizeof(bad.tpl), "nonsense");
  CHECK(!validLook(bad));
  bad = sample();
  std::snprintf(bad.boxes, sizeof(bad.boxes), "v1;sb1;0,0,9,9,clock");
  CHECK(!validLook(bad));
  bad = sample();
  std::snprintf(bad.scr[0], sizeof(bad.scr[0]), "v1;broken");
  CHECK(!validLook(bad));
  bad = sample();
  std::snprintf(bad.win, sizeof(bad.win), "06:00-09:00;07:00-08:00;;");  // overlapping windows
  CHECK(!validLook(bad));
}

// Every built-in look loads as it is: a known template or valid boxes, valid screens and windows.
void test_builtins() {
  CHECK_EQ(BUILTIN_COUNT, 5);
  for (int i = 0; i < BUILTIN_COUNT; i++) {
    const Builtin& b = BUILTINS[i];
    CHECK_EQ(b.id, i + 1);
    const Look& l = b.look;
    if (!std::strcmp(l.tpl, "custom")) {
      layouts::BoxLayout box;
      CHECK(layouts::parseBoxes(l.boxes, box));
    } else {
      CHECK(!std::strcmp(layouts::templateByKey(l.tpl).key, l.tpl));
    }
    CHECK(l.count >= 1 && l.count <= screens::MAX_SCREENS);
    for (int s = 0; s + 1 < l.count; s++) {
      const char* v = l.scr[s];
      layouts::BoxLayout box;
      CHECK(!std::strcmp(v, "privacy") || (!std::strncmp(v, "v1;", 3) && layouts::parseBoxes(v, box)) ||
            !std::strcmp(layouts::templateByKey(v).key, v));
    }
    screens::Window w[screens::MAX_SCREENS];
    screens::parseWindows(l.win, w);
    CHECK(!screens::windowsOverlap(w, l.count));
    CHECK(l.show == ALL_WIDGETS && l.sleep && l.pic);
  }
}

}  // namespace

int main() {
  test_hash();
  test_file_round_trip();
  test_file_broken();
  test_reuse_in_place();
  test_names();
  test_ids();
  test_builtins();
  test_look_json_and_valid();
  return finish("profiles");
}

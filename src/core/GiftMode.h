#pragma once
// Gift mode, "Neu einrichten" (stage 9 part B, docs/plans/STAGE9_PROFILES_GIFT_HELP.md): the WLAN is
// forgotten, everything else kept; the device shows a gift screen with a greeting and sleeps until
// the button. The next start shows the welcome screen (the hotspot with the greeting); saving a WLAN
// ends the gift mode. Plain C++, tested on the PC (tests/host/test_gift_mode.cpp).
#include <cstdint>
#include <cstring>

#include "../i18n/Strings.h"
#include "../personal/PersonalText.h"

namespace gift {

constexpr int GREETING_CHARS = 60;
constexpr unsigned GREETING_MAX = 181;  // bytes (UTF-8, the screen font's characters) + 1

// 0-60 characters, each one the screen font has (empty: the default greeting).
inline bool validGreeting(const char* s, bool (*fontHas)(uint32_t)) {
  if (!s || std::strlen(s) >= GREETING_MAX) return false;
  int chars = 0;
  for (; *s; chars++) {
    int len;
    if (!fontHas(personal::utf8Decode(s, &len))) return false;
    s += len;
  }
  return chars <= GREETING_CHARS;
}

// The greeting to draw: the stored one, "Willkommen!" / "Welcome!" when it is empty or only spaces.
inline const char* greetingOr(const char* msg, i18n::Lang lang) {
  for (const char* p = msg; p && *p; p++)
    if (*p != ' ') return msg;
  return i18n::text(i18n::S::GiftWelcome, lang);
}

enum class Start { Dashboard, Welcome, Hotspot };

// What a start without a setup request shows: the dashboard with a WLAN; without one the welcome
// screen of a gift, or the plain setup hotspot.
inline Start startScreen(bool hasWifi, bool giftPending) {
  if (hasWifi) return Start::Dashboard;
  return giftPending ? Start::Welcome : Start::Hotspot;
}

// A gift's hotspot goes to sleep after its timeout (the welcome screen stays, a tap starts it again);
// a plain first start keeps the hotspot on as before.
inline bool sleepsAfterTimeout(Start s) { return s == Start::Welcome; }

// The gift mode lasts until a WLAN is saved.
inline bool stillPending(bool pending, bool wifiSaved) { return pending && !wifiSaved; }

}  // namespace gift

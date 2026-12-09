#pragma once
// The profiles on the device (stage 9 part A): the current look from the settings and back, the own
// profiles in /profiles.json (user data partition). The rules are in Profiles.h.
#include "Profiles.h"

constexpr const char* PROFILES_FILE = "/profiles.json";  // erased by a factory reset (UserStore.cpp)

void currentLook(profiles::Look& out);  // the look in the settings (filled in: no 1 KB copy on the stack)
void applyLook(const profiles::Look& look);  // into the settings (configSave() stores them)
bool loadOwnProfiles(profiles::OwnList& out);
bool saveOwnProfiles(const profiles::OwnList& list);
// The active profile's look differs from the one applied or saved last.
bool profileChanged();

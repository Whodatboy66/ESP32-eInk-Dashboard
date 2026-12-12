#pragma once
// The wake cycle (called from setup()): see App.cpp.
void appSetup();
// Deep sleep with only the button as wake (the gift screen; a gift's hotspot after its timeout).
[[noreturn]] void sleepUntilButton();

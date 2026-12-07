#pragma once
// The wake cycle (called from setup()): see App.cpp.
void appSetup();
// Stage 9: deep sleep with only the button as wake (the gift screen; a gift's hotspot after its timeout).
[[noreturn]] void sleepUntilButton();

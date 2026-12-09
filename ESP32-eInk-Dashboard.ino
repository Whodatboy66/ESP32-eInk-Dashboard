// ESP32 ePaper desk dashboard (fork of VoIPshare/ESP32-eInk-Dashboard).
// The firmware lives in src/: core/ (wake cycle, settings, logging), hardware/, services/,
// widgets/, ui/, web/ (setup page), update/ (over-the-air updates), input/.
// Overview: docs/plans/STAGE2_FOUNDATION.md.
#include "src/core/App.h"
#include "src/web/SetupServer.h"

// Build 100: the loop task (the whole wake, the setup app's web server, its JSON answers and the redraw in
// setup mode) gets 16 KB of stack instead of 8 KB; tools/dev/stack_frames.py keeps single frames small.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

void setup() {
  appSetup();  // one wake; ends in deep sleep, or in setup mode
}

void loop() {
  setupModeLoop();  // only does something while the setup page is open
}

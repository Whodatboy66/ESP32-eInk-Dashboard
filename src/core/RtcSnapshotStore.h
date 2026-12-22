#pragma once
// Saves the sleep-memory data to flash before a restart that goes back into setup mode (a saved
// setting), and puts it back after that restart (RtcSnapshot.h: same firmware build, checksum). Leaving
// setup mode is a clean start as always: everything loaded once and fully redrawn.
bool rtcSnapshotSave();
// At the start of a wake: removes a stored copy in any case and puts it back only when intoSetup (the
// restart was asked to go back into setup mode) and the board restarted by software. True if put back.
bool rtcSnapshotRestore(bool intoSetup);

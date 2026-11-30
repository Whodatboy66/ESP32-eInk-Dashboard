#pragma once
// The sleep screen (stage 8 part C, task C3): a sleeping moon, "Schläft bis 06:00" and a line for
// tomorrow (first appointment, weather, holiday: whatever the store has). Drawn once at the start of
// the night quiet hours (setting sleep_on) or as a screen of its own ("sleep").
// untilMinute: minute of the day it sleeps until (-1: none, "Schläft").
void drawSleepScreen(int untilMinute);

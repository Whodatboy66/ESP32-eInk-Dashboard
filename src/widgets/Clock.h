#pragma once
// Clock widget (layout ID 1): the time in a design per box size (ClockLayout.h), in the device's
// time zone.
struct LayoutItem;
void updateClock(LayoutItem* infoClock);
// Local time in the device's time zone (UTC while none is set): for everything drawn and logged.
void useDeviceTimezone();

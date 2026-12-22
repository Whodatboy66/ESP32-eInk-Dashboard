#pragma once
// Internet time (SNTP). The clock widget applies the timezone.
void initTime();
// Waits for the SNTP client (started by initTime) to set the clock.
bool waitForNtpSync(unsigned long timeoutMs);
// The last sync of this wake: how far the device's clock was off (the internet time minus the clock, in
// seconds) and the clock's own time at that moment. False when no sync happened since initTime().
bool ntpLastOffset(double& offsetS, double& deviceTimeS);

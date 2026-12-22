#include "TimeService.h"

#include <Arduino.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>

#include "../../app.h"

// NTP sync, keeping the device's time zone: configTime(0, 0, ...) would set TZ to UTC, and
// everything until the next widget set it again (log times, "today", edit mode) would run on UTC
// (times jumping between 16:xx and 17:xx).
// The clock before SNTP sets it, and the millisecond counter then (it runs from the crystal while
// awake): at the sync, the clock would read base + elapsed milliseconds; the difference is its error.
static struct timeval syncBase;
static unsigned long syncBaseMs = 0;
static volatile bool syncSeen = false;  // set last, after the values (the callback runs in the SNTP task)
static double syncOffsetS = 0, syncDeviceS = 0;

static void onTimeSync(struct timeval* tv) {
  const double expected = syncBase.tv_sec + syncBase.tv_usec / 1e6 + (millis() - syncBaseMs) / 1000.0;
  syncOffsetS = tv->tv_sec + tv->tv_usec / 1e6 - expected;
  syncDeviceS = expected;
  __sync_synchronize();
  syncSeen = true;
  // The next sync of the same session (SNTP repeats it hourly in edit mode) is measured from here.
  syncBase = *tv;
  syncBaseMs = millis();
}

void initTime() {
  gettimeofday(&syncBase, nullptr);
  syncBaseMs = millis();
  syncSeen = false;
  sntp_set_time_sync_notification_cb(onTimeSync);
  configTzTime(device_timezone[0] ? device_timezone : "UTC0", "pool.ntp.org", "time.nist.gov");
}

bool ntpLastOffset(double& offsetS, double& deviceTimeS) {
  if (!syncSeen) return false;
  __sync_synchronize();
  offsetS = syncOffsetS;
  deviceTimeS = syncDeviceS;
  return true;
}

// Waits for SNTP (started by initTime) to set the clock. The status is read once per round: reading
// COMPLETED resets it.
bool waitForNtpSync(unsigned long timeoutMs) {
  const unsigned long t0 = millis();
  bool synced = false;
  for (; millis() - t0 < timeoutMs; delay(50))
    if ((synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED)) break;
  if (!synced) synced = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED;
  // The status reads "completed" just before the sync callback has stored the clock's error.
  for (const unsigned long t1 = millis(); synced && !syncSeen && millis() - t1 < 200;) delay(5);
  DBGF("NTP %s after %lu ms", synced ? "synced" : "NOT synced", millis() - t0);
  return synced;
}

// The wake cycle. Every minute the board wakes from deep sleep, decides what to do (WakePlan),
// fetches what is due, redraws what changed and sleeps again until the next minute.
//
// appSetup() runs the steps of one wake in this order:
// startWake, loadSettings, startedSetup, buttonAndUpdates, chooseScreen, planPower, criticalOrNight,
// planWork, drawClockEarly, download, drawScreen, finishWake. A step that ends the wake (setup mode,
// the charge screen, the night) returns true or sleeps itself.
#include "App.h"
#include "CrashTrail.h"
#include "RtcSnapshotStore.h"

#include <Arduino.h>
#include <WiFi.h>
#include <memory>
#include <new>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "../../app.h"
#include "../hardware/BatteryMonitor.h"
#include "../hardware/EpaperDriver.h"
#include "../hardware/PinMapping.h"
#include "../hardware/StatusLed.h"
#include "../hardware/TouchController.h"
#include "../services/Bambu.h"
#include "../services/Fetchers.h"
#include "FeedSchedule.h"
#include "SleepDrift.h"
#include "../services/TimeService.h"
#include "../services/WifiService.h"
#include "../update/OtaFlow.h"
#include "../update/UpdatePolicy.h"
#include "../web/SetupServer.h"
#include "../widgets/Clock.h"
#include "../widgets/Dashboard.h"
#include "../widgets/Registry.h"
#include "../widgets/MonthView.h"
#include "../widgets/Personal.h"
#include "../personal/UserStore.h"
#include "../widgets/StatusBar.h"
#include "../widgets/Widgets.h"
#include "AppState.h"
#include "ConfigManager.h"
#include "Problems.h"
#include "DataStore.h"
#include "RealTime.h"
#include "Screens.h"
#include "../widgets/SleepScreen.h"
#include "../services/Picture.h"
#include "../services/SplitPicture.h"
#include "../widgets/PrinterLayout.h"
#include "WakePlan.h"
#include "PowerPlan.h"
#include "../ui/Canvas.h"
#include "../ui/SparseFont.h"

bool fullRefresh;  // this wake redraws the whole screen

// Minute the clock was drawn in this wake (redrawn if the minute changes during the network work).
static long clockDrawnMinute = -1;
// Personal widgets: the day they were drawn for (due labels, "in 3 d"), and the birthday
// calendar link: the day it was read, and when to try again after a failure.
RTC_DATA_ATTR static long personalDrawnDay = 0;
RTC_DATA_ATTR static long tasksPurgedDay = 0;  // done tasks older than 30 days: removed once a day
// The birthday link: once a day, after a failure once an hour. School holidays: once a
// week, after a failure after 6 hours (src/core/FeedSchedule.h).
RTC_DATA_ATTR static FeedState bdayFeed;
RTC_DATA_ATTR static FeedState schoolFeed;
RTC_DATA_ATTR static FeedState wasteFeed;  // the town's pickups, once a day, 6 h after a failure
// Printer (MQTT): failed connections in a row and the time before which it isn't asked again.
RTC_DATA_ATTR static uint8_t bambuFailures = 0;
RTC_DATA_ATTR static time_t bambuRetryAfter = 0;  // a changed link is read right away

// Power: battery saver on at the last wake (hysteresis), the night note already shown,
// the "please charge" screen shown.
RTC_DATA_ATTR static bool saverWasOn = false;
// The deep-sleep timer's drift, learned from the internet time (SleepDrift.h), and the clock when the
// last sleep began (the correction after the wake).
RTC_DATA_ATTR static int32_t sleepDriftPpm = 0;
RTC_DATA_ATTR static int64_t sleepStartUs = 0;
RTC_DATA_ATTR static bool nightShown = false;
RTC_DATA_ATTR static bool criticalShown = false;
// Several screens (Screens.h): the one shown, a tapped one, and the scheduled screen when it was
// tapped (the tapped one stays until that changes).
RTC_DATA_ATTR int8_t screenShown = 0;
RTC_DATA_ATTR static int8_t tapScreen = -1;
RTC_DATA_ATTR static int8_t tapScheduled = -1;
// The picture of the day: the day it was loaded, and when to try again after a failure.
RTC_DATA_ATTR static long pictureDay = 0;
RTC_DATA_ATTR static time_t pictureRetryAt = 0;
// The split picture of the Picture box: its own day and retry time.
RTC_DATA_ATTR static long splitDay = 0;
RTC_DATA_ATTR static time_t splitRetryAt = 0;

constexpr uint32_t LOW_POWER_MHZ = 80;
constexpr unsigned long SERIAL_BAUD = 115200;
constexpr int NIGHT_TAP_MIN = 5;  // a tap at night shows the day screen this long (sleep screen on)

static int historyStepMin = 0;  // this wake's clock interval, for the battery history

// What the steps of one wake share (lives in appSetup's frame for the whole wake).
struct Wake {
  esp_sleep_wakeup_cause_t cause;
  bool coldBoot = false;
  bool buttonWoke = false;
  bool bootButtonSetup = false;  // BOOT held after a reset (BOOT_BUTTON_PIN boards)
  bool forceFetch = false;       // a full redraw draws from the store; only these download everything
  const char* wakeMsg = "";
  uint16_t problemsAtStart = 0;  // a change is worth keeping in the diagnostics log
  bool screenTap = false;
  bool screenChanged = false;
  power::Inputs powerIn;
  power::Plan powerPlan;
  // The boxes on the screen (nullptr: the widget isn't on this layout).
  LayoutItem *infoClock = nullptr, *infoEvent = nullptr, *infoStocks = nullptr, *infoOpenMeteo = nullptr,
             *infoBambu = nullptr, *infoTracking = nullptr, *infoBattery = nullptr, *infoCalendar = nullptr,
             *infoTasks = nullptr, *infoNote = nullptr, *infoBirthdays = nullptr, *infoWaste = nullptr,
             *infoCountdown = nullptr;
  time_t nowTs = 0;
  int otaTodayKey = 0;
  WakeInputs wake;
  WakePlan plan;
  // What this wake loads and draws (from the plan, then changed by the downloads).
  bool eventIf = false, stocksIf = false, openMeteoIf = false, trackingIf = false, calendarIf = false,
       batteryIf = false, bambuIf = false, bambuRetry = false, makerworldDue = false, flightStatusDue = false,
       eventRedraw = false, ntpDue = false, otaNightDue = false, needWiFi = false;
  long todayNum = 0;
  bool personalRedraw = false;
  uint32_t bdayHash = 0;
  bool bdayFeedDue = false;
  char schoolUrl[CFG_ICS_URL_MAX + 96];
  uint32_t schoolHash = 0;
  bool schoolFeedDue = false;
  uint32_t wasteHash = 0;
  bool wasteFeedDue = false;
  bool wasteRedraw = false;
  bool needPicture = false;
  std::unique_ptr<uint8_t[]> pictureBuf;  // the picture of the day: from its download until it is drawn
  picture::Meta pictureMeta;
  bool pictureOk = false;
  bool needSplit = false;  // the split picture of the Picture box
  std::unique_ptr<uint8_t[]> splitBuf;
  picture::Meta splitMeta;
  bool splitOk = false;     // this wake's download succeeded
  bool splitShown = false;  // fresh or cached: a picture can be drawn
  bool makerworldRedraw = false;
  bool trackingRedraw = false;
};

// The minute on the clock (changes exactly when HH:MM does).
static long minuteNow() { return (long)(time(nullptr) / 60); }

// A data type's refresh interval in minutes (its own setting; the clock interval caps it
// in WakePlan / DataStore.h).
static int intervalOf(Service svc) { return data_interval[(int)svc]; }

// After a data service's download: its result for the retries and the "old" mark (ServiceState.h),
// its problem flag (also for a part that failed, e.g. one stock symbol), and whether its box is
// redrawn: after a success, on a full refresh, or once a failure made the data old (a failed fetch
// normally keeps the box's picture; old data is redrawn so the "old" mark appears).
static bool afterFetch(Service svc, bool ok, bool partFailed, uint16_t problem) {
  const time_t intervalS = (time_t)intervalOf(svc) * 60;
  recordResult(serviceStates[(int)svc], ok, time(nullptr), intervalS);
  setProblem(problem, !ok || partFailed);
  return ok || fullRefresh || isStale(serviceStates[(int)svc], time(nullptr), intervalS);
}

// Everything fresh: a full refresh with new data for every box (a button wake, a layout change, the
// charge screen or the night over).
static void refreshAndLoadAll(Wake& w) {
  fullRefresh = true;
  w.forceFetch = true;
  bootCount = 0;
}

// A full refresh drawn from the store (after an update screen covered the dashboard).
static void refreshFromStore() {
  fullRefresh = true;
  bootCount = 0;
}

// The next flight in the calendar is followed from 6 hours before departure until it lands.
static void followNextFlight(time_t now) {
  const CalEventItem& next = cal.nextFlight;
  if (!next.start || next.start == liveFlight.calStart || next.start - now >= FLIGHT_LIVE_BEFORE_S) return;
  liveFlight = {};
  liveFlight.calStart = next.start;
  liveFlight.calEnd = next.end;
  snprintf(liveFlight.title, sizeof(liveFlight.title), "%s", next.title);
  extractFlightNumber(liveFlight.title, liveFlight.number, sizeof(liveFlight.number));
}

// The button wakes the board from deep sleep (input HIGH). A press still going on is finished first
// by the button task (it restarts for a gesture, or flags a fault after BUTTON_FAULT_MS), so it
// isn't lost; the pin is read too, for a press the task hasn't polled yet (bounded wait).
static void armButtonWake() {
  const gpio_num_t pin = getDemoWakeGpio();
  const unsigned long t0 = millis();
  while ((buttonBusy || digitalRead(activePins.demoButton) == HIGH) && !buttonFaulted &&
         millis() - t0 < BUTTON_FAULT_MS + 1000UL)
    delay(10);
  if (digitalRead(activePins.demoButton) == HIGH) {
    // Stuck HIGH: a button wake would fire at once and keep the board awake. Timer wakes only,
    // until it reads LOW again.
    DBG(F("[Button] input stuck HIGH: button wake off for this sleep"));
    return;
  }
  buttonFaulted = false;  // it reads LOW: the sensor is fine again
  esp_sleep_enable_ext1_wakeup(1ULL << pin, ESP_EXT1_WAKEUP_ANY_HIGH);
  // The pull-down stays on in sleep (latched by the pad hold, released at the next wake), so a
  // missing sensor can't float HIGH and wake the board.
  if (rtc_gpio_is_valid_gpio(pin)) {
    rtc_gpio_pullup_dis(pin);
    rtc_gpio_pulldown_en(pin);
  }
}

// Deep sleep: display off (if it was used), button wake armed, the diagnostics log written.
// timerUs 0: no timer wake (critical battery: only the button wakes it).
[[noreturn]] static void sleepNow(uint64_t timerUs, bool displayUsed, bool hibernateDisplay, bool keepLog) {
  // hibernate() also clears the controller's buffer that partial refreshes compare against: only
  // before a full refresh. powerOff() keeps it for the next partial one.
  if (displayUsed) hibernateDisplay ? display.hibernate() : display.powerOff();
  if (hasDisplayPowerPin()) gpio_hold_en((gpio_num_t)activePins.displayPower);  // stays as it is in sleep
  if (hasDemoButtonPin()) armButtonWake();
  if (timerUs) esp_sleep_enable_timer_wakeup(sleepdrift::timerUs(timerUs, sleepDriftPpm));
  // Diagnostics (setup app): the battery once an hour; this wake's log if it did something.
  batteryHistorySample(historyStepMin, (int)(power::quietHours(quiet_on, quiet_from, quiet_to) * 60.0 + 0.5));
  if (keepLog) logKeepThisWake();
  logFlush();
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  sleepStartUs = (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
  esp_deep_sleep_start();
  for (;;) {}  // not reached
}

// The sleep after a wake in the quiet hours, from the time it ends (PowerPlan.h: a tap's refresh can
// cross a minute or the end of the night).
static uint64_t nightSleepNow(int stepMin) {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (uint64_t)power::sleepAfterNightWake(tv.tv_sec, tv.tv_usec, localMinuteOfDay(tv.tv_sec), quiet_from, quiet_to,
                                              stepMin, WAKE_AFTER_MINUTE_MS);
}

// One screen-filling picture with a full refresh: the "please charge" screen, the sleep screen.
template <typename Draw>
static void drawWholeScreen(Draw draw) {
  initDisplay(true);
  display.setFullWindow();
  display.firstPage();
  do {
    canvas().fillScreen(GxEPD_WHITE);
    draw();
  } while (display.nextPage());
}

// The start: CPU speed, serial, the BOOT button after a reset, why the board woke, and whether this
// wake is a full refresh.
static void startWake(Wake& w) {
  // Most wakes only redraw the clock: 80 MHz, full speed only for Wi-Fi (TLS is CPU bound: at
  // 80 MHz the radio would stay on longer).
  cpuFullMhz = getCpuFrequencyMhz();
  setCpuFrequencyMhz(LOW_POWER_MHZ);
  Serial.begin(SERIAL_BAUD);
  w.cause = esp_sleep_get_wakeup_cause();
  w.coldBoot = w.cause == ESP_SLEEP_WAKEUP_UNDEFINED;
  // Back from a restart into setup mode (a saved setting): the sleep memory as it was (RtcSnapshotStore.h).
  if (w.coldBoot) rtcSnapshotRestore(setupRequest == SETUP_REQUEST_EDIT_MAGIC || setupRequest == SETUP_REQUEST_AP_MAGIC);
  // After a deep sleep: the clock put right by the timer's learned drift (SleepDrift.h).
  if (!w.coldBoot && sleepStartUs && sleepDriftPpm) {
    struct timeval tv;
    gettimeofday(&tv, nullptr);
    const int64_t now = (int64_t)tv.tv_sec * 1000000 + tv.tv_usec;
    if (now > sleepStartUs) {
      const int64_t fixed = now + sleepdrift::correctionUs(now - sleepStartUs, sleepDriftPpm);
      tv.tv_sec = (time_t)(fixed / 1000000);
      tv.tv_usec = (suseconds_t)(fixed % 1000000);
      settimeofday(&tv, nullptr);
    }
  }
  // After a reset / flash (not a timer wake): watch the BOOT button for a few seconds (backup
  // way into setup mode). The wait also gives the USB serial monitor time to attach.
  if (w.coldBoot) {
#ifdef BOOT_BUTTON_PIN
    w.bootButtonSetup = waitForBootButtonSetup();
#elif DEBUG
    delay(3000);  // no BOOT button watch: still time for a serial monitor
#endif
#if CONFIG_IDF_TARGET_ESP32
    delay(2000);  // the classic ESP32 after power-up / reset (not on every wake)
#endif
  }
  forceSuperMiniLedsOff();  // the SuperMini's LEDs (does nothing on other boards)

  // A full refresh once a day (bootCount counts minutes) and after a button wake.
  fullRefresh = bootCount % (60 * 24) == 0;
  w.buttonWoke = w.cause == ESP_SLEEP_WAKEUP_EXT1;
  if (w.buttonWoke) refreshAndLoadAll(w);
  // Logged after the settings are loaded: the time zone (log times) comes with them.
  w.wakeMsg = w.buttonWoke ? "Wake: the button"
              : w.cause == ESP_SLEEP_WAKEUP_TIMER ? "Wake: timer"
              : w.coldBoot ? "Start: power-up, reset or update"
                           : "Wake: other cause";
  // An update screen covered the dashboard during the last wake: redraw everything (from the store).
  if (redrawAll) {
    redrawAll = false;
    refreshFromStore();
  }
}

// Why the board started without a wake from deep sleep (logged, so a crash in setup mode doesn't look
// like a plain start).
RTC_NOINIT_ATTR crashtrail::Trail crashtrail::trail;

static const char* resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_EXT: return "reset pin";
    case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "CRASH (panic)";
    case ESP_RST_INT_WDT: return "CRASH (interrupt watchdog)";
    case ESP_RST_TASK_WDT: return "CRASH (task watchdog)";
    case ESP_RST_WDT: return "CRASH (watchdog)";
    case ESP_RST_BROWNOUT: return "brownout (power too low)";
    case ESP_RST_DEEPSLEEP: return "deep sleep";
    default: return "other";
  }
}

// The settings, the local time zone, the log's first lines, the update state after a restart.
static void loadSettings(Wake& w) {
  configLoad();
  w.problemsAtStart = problems;
  // Local time for everything drawn (set here, not by the clock widget: a layout may have no clock).
  useDeviceTimezone();
  logPrintln(w.wakeMsg);
  if (w.coldBoot) {
    logPrintf("Restart reason: %s\n", resetReasonText());
    const esp_reset_reason_t why = esp_reset_reason();
    if (why != ESP_RST_POWERON && why != ESP_RST_SW && crashtrail::trail.magic == crashtrail::MAGIC) {
      crashtrail::trail.step[sizeof(crashtrail::trail.step) - 1] = '\0';
      logPrintf("Last step before the restart: %s\n", crashtrail::trail.step);
      logKeepThisWake();
    }
  }
  crashtrail::trail.magic = 0;
  DBGF("Firmware %s (build %d, %s, %s, settings schema %d), auto update %s, channel %s", FW_VERSION,
       FW_BUILD, FW_VARIANT, FW_DISPLAY, FW_CONFIG_SCHEMA, otaAutoInstall ? "on" : "off",
       ota::channelName(otaBeta));
  otaReadBootState();
  if (w.coldBoot) configCheckSerialFactoryReset();  // after otaReadBootState: confirms a pending update
#ifdef OTA_TEST_CRASH
  // Test build only: crash in the first start after an over-the-air install,
  // before the update can confirm itself. Never crashes when flashed over USB.
  if (otaPendingVerify) {
    logPrintln("[OTA test] crashing on purpose");
    Serial.flush();
    abort();
  }
#endif
}

// Setup asked for before this start: true if setup mode, edit mode or the hotspot took over.
static bool startedSetup(const Wake& w) {
  // Setup hold while the board was awake: edit mode on the home network if Wi-Fi works, else the setup hotspot (startSetup).
  // "Change Wi-Fi" in the app asks for the hotspot directly.
  if (setupRequest == SETUP_REQUEST_AP_MAGIC) {
    setupRequest = 0;
    startAP();
    return true;
  }
  // Restarted into setup: after saving in edit mode (back into it), or by a setup hold while awake.
  const uint32_t request = setupRequest;
  if (request == SETUP_REQUEST_EDIT_MAGIC || request == SETUP_REQUEST_MAGIC) {
    setupRequest = 0;
    if (request == SETUP_REQUEST_EDIT_MAGIC) startEditMode();
    else startSetup();
    return true;
  }

#ifdef BOOT_BUTTON_PIN
  // Setup mode asked by holding BOOT right after a reset (works without the touch sensor).
  if (w.bootButtonSetup) {
    if (isPinInActiveConfig(BOOT_BUTTON_PIN)) {
      logPrintf("BOOT held, but GPIO%d is used by the pin map: ignored\n", BOOT_BUTTON_PIN);
    } else {
      logPrintln("BOOT held after reset -> AP config mode");
      startAP();
      return true;
    }
  }
#else
  (void)w;
#endif
  return false;
}

// The button's gesture of this wake (setup hold, reboot, double tap, a tap for the next screen), the
// button task, the update screen and the update check after a restart. True if setup mode took over.
static bool buttonAndUpdates(Wake& w) {
  // The button first: the hold time counts from the wake, as the user feels it.
  const int action = readWakeButtonAction();
  if (action == BUTTON_ACTION_AP) {
    startSetup();
    return true;
  }
  if (action == BUTTON_ACTION_REBOOT) {
    otaConfirmByUser("reboot hold");
    logFlush(true);
    ESP.restart();
  }
  const bool updateScreenRequested = action == BUTTON_ACTION_UPDATE;
  // A single tap with several screens: the next screen, drawn from the store (no downloads); it stays
  // until the next tap or until the schedule changes. With one screen a tap still loads everything
  // fresh.
  w.screenTap = w.buttonWoke && action == BUTTON_ACTION_NONE && screen_count >= 2;
  if (w.screenTap) w.forceFetch = false;
  // From here a watcher task follows the button while the dashboard is awake (TouchController.cpp).
  constexpr uint32_t BUTTON_TASK_STACK = 3072;
  constexpr UBaseType_t BUTTON_TASK_PRIORITY = 2;
  if (hasDemoButtonPin()) xTaskCreate(buttonWatchTask, "button", BUTTON_TASK_STACK, nullptr, BUTTON_TASK_PRIORITY, nullptr);

  // Update screen: double tap, or "Check for updates now" on the setup page (before the restart).
  bool setupPageUpdate = updateRequest == UPDATE_REQUEST_MAGIC;
  updateRequest = 0;
  if (setupPageUpdate || updateScreenRequested) {
    runUpdateSession(setupPageUpdate ? OtaTrigger::SetupPage : OtaTrigger::DoubleTap);
    refreshFromStore();  // the update screen covered the dashboard
  }
  otaBootCheck();
#ifdef OTA_TEST_HANG
  // Test build only: hang after "Updated to" in the first start after an
  // over-the-air install; the 3-minute timer must restart the board and roll back.
  if (otaPendingVerify) {
    logPrintln("[OTA test] hanging on purpose");
    for (;;) delay(1000);
  }
#endif
  return false;
}

// Which screen now: a tapped one, else by time window, else the first; its layout.
// A changed layout (template, a widget on or off) is drawn with a full refresh, everything fetched,
// so no ghosts of the old one stay.
static void chooseScreen(Wake& w) {
  {
    const int minuteOfDay = localMinuteOfDay(time(nullptr));
    screens::Window windows[screens::MAX_SCREENS];
    screens::parseWindows(screen_windows, windows);
    const int scheduled = screens::scheduledScreen(screen_count, windows, minuteOfDay);
    if (w.screenTap) {
      tapScreen = (int8_t)screens::nextScreen(screenShown, screen_count);
      tapScheduled = (int8_t)scheduled;
      DBGF("[Screens] tap: screen %d (stays until the next tap or window)", tapScreen + 1);
    }
    if (tapScreen >= 0 && scheduled != tapScheduled) tapScreen = -1;  // a window started or ended
    const int chosen = screens::chooseScreen(screen_count, windows, minuteOfDay, tapScreen, tapScheduled);
    if (chosen != screenShown) {
      DBGF("[Screens] screen %d -> %d", screenShown + 1, chosen + 1);
      screenShown = (int8_t)chosen;
      w.screenChanged = true;
      fullRefresh = true;
    }
  }
  layouts::Result lay = loadScreen(screenShown);
  if (lay.fellBack) DBGF("Layout \"%s\" not usable: Classic used", layout_template);
  // The layout as configured (a merge for a switched-off printer isn't a change of it: no downloads).
  uint32_t laySig = layoutBaseSignature;
  if (w.screenChanged) {
    layoutSignature = laySig;  // another screen: drawn from the store, no downloads
  } else if (laySig != layoutSignature) {
    if (layoutSignature != 0 && !fullRefresh) DBG(F("Layout changed: full refresh"));
    refreshAndLoadAll(w);
    layoutSignature = laySig;
  }
}

// Power (src/core/PowerPlan.h): clock interval, night quiet hours, battery saver,
// critical battery. Measured now, before Wi-Fi: the voltage doesn't sag yet.
static void planPower(Wake& w) {
  power::Inputs& powerIn = w.powerIn;
  powerIn.minuteOfDay = localMinuteOfDay(time(nullptr));
  powerIn.clockInterval = clock_interval;
  powerIn.quietOn = quiet_on;
  powerIn.quietFrom = quiet_from;
  powerIn.quietTo = quiet_to;
  powerIn.batteryPct = batteryPercentNow();
  powerIn.usb = usbPowered();
  powerIn.saverWasOn = saverWasOn;
  powerIn.criticalWasOn = criticalShown;
  powerIn.buttonWake = w.buttonWoke;
  w.powerPlan = power::decide(powerIn);
  const power::Plan& powerPlan = w.powerPlan;
  historyStepMin = powerPlan.stepMin;
  if (powerPlan.saverOn != saverWasOn)
    DBGF("[Power] battery saver %s (%d %%)", powerPlan.saverOn ? "on" : "off", powerIn.batteryPct);
  saverWasOn = powerPlan.saverOn;
  {
    power::Plan shown = powerPlan;
    if (powerPlan.night) shown.mode = power::Mode::Night;  // also after a tap at night
    power::note(shown, clock_interval, quiet_to, powerNote, sizeof(powerNote), ui_lang);
  }
  if (textHash(powerNote) != powerNoteShown) forceUpdateStatusBar = true;
  // The counter advances in steps of the wake interval: keep it on a multiple of it (the step
  // changes when the saver starts or the setting changes), so hourly fetches stay hourly.
  if (powerPlan.stepMin > 1 && bootCount % powerPlan.stepMin)
    bootCount = (uint16_t)(((bootCount + powerPlan.stepMin - 1) / powerPlan.stepMin * powerPlan.stepMin) % 10080);
}

// Critical battery: the charge screen once, then a battery check once an hour (sleeps). The night:
// the note in the status bar or the sleep screen once, then one long sleep (sleeps). After either,
// the next wake loads everything fresh.
static void criticalOrNight(Wake& w) {
  const power::Plan& powerPlan = w.powerPlan;
  if (powerPlan.mode == power::Mode::Critical) {
    bool drew = false;
    if (!criticalShown || w.powerIn.buttonWake) {
      DBGF("[Power] battery critical (%d %%): charge screen, battery check once an hour", w.powerIn.batteryPct);
      const float volts = readBattery();
      drawWholeScreen([volts] { drawChargeScreen(volts); });
      drew = true;
      criticalShown = true;
    }
    // Once an hour only the battery is read (nothing drawn): back to the dashboard once it charged.
    sleepNow((uint64_t)power::CRITICAL_CHECK_MIN * 60 * 1000000ULL, drew, true, drew);
  }
  if (criticalShown) {  // charged again: everything fresh
    criticalShown = false;
    refreshAndLoadAll(w);
  }
  if (powerPlan.mode == power::Mode::Night) {
    bool drew = false;
    if (!nightShown) {  // first wake of the night: the note in the status bar, then one long sleep
      DBGF("[Power] night until %02d:%02d", quiet_to / 60, quiet_to % 60);
      LayoutItem* bar = getLayout(box::STATUS);
      if (sleep_on) {  // the sleep screen instead (drawn once, full refresh)
        drawWholeScreen([] { drawSleepScreen(quiet_to); });
        drew = true;
      } else if (bar) {
        initDisplay(false);
        updatePartial(bar, drawStatus);
        drew = true;
      }
      nightShown = true;
    }
    sleepNow(nightSleepNow(powerPlan.stepMin), drew, false, drew);
  }
  if (nightShown && !powerPlan.night) {  // morning: everything fresh
    DBG(F("[Power] quiet hours over: full refresh"));
    nightShown = false;
    refreshAndLoadAll(w);
  }
}

// The inputs of the wake plan (src/core/WakePlan.h).
static void fillWakeInputs(Wake& w) {
  WakeInputs& wake = w.wake;
  const time_t nowTs = w.nowTs;
  wake.now = nowTs;
  wake.bootCount = bootCount;
  wake.stepMin = w.powerPlan.stepMin;
  wake.fullRefresh = fullRefresh;
  wake.buttonWake = w.buttonWoke;
  // Present = on the layout (every item has a refresh > 0, so this equals "pointer not null").
  auto refreshOf = [](LayoutItem* item) { return item ? item->Refresh : 0; };
  wake.eventRefresh = refreshOf(w.infoEvent);
  wake.stocksRefresh = refreshOf(w.infoStocks);
  wake.weatherRefresh = refreshOf(w.infoOpenMeteo);
  wake.trackingRefresh = refreshOf(w.infoTracking);
  wake.batteryRefresh = refreshOf(w.infoBattery);
  wake.calendarRefresh = refreshOf(w.infoCalendar);
  wake.bambuRefresh = refreshOf(w.infoBambu);
  wake.hasIcsFeeds = hasIcsFeeds();
  wake.hasAerodataboxKey = aerodatabox_key[0] != '\0';
  // MakerWorld's counters are only fetched when its view is the idle one (prn_idle).
  wake.hasMakerworldUid = !prnlayout::showIdlePrinter(makerworld_uid[0] != '\0', printer_idle);
  wake.isPrinting = isPrinting;
  wake.previousIsPrinting = previousIsPrinting;
  wake.pendingBambuRetry = pendingBambuRetry;
  wake.hasPrinterMqtt = mqtt_ip[0] && mqtt_sn[0] && mqtt_pass[0];
  wake.bambuRetryAfter = bambuRetryAfter;
  wake.printViewOnScreen = printViewOnScreen;
  wake.showPrintView = showPrintView();
  wake.makerworldLastFetch = makerworldLastFetch;
  wake.lastNtpSync = lastNtpSync;
  wake.wifiFailures = wifiFailures;
  wake.wifiRetryAfter = wifiRetryAfter;
  wake.otaNightDue = w.otaNightDue;
  wake.otaPendingVerify = otaPendingVerify;
  wake.weatherRetry = retryDue(serviceStates[(int)Service::Weather], nowTs);
  wake.stocksRetry = retryDue(serviceStates[(int)Service::Stocks], nowTs);
  wake.calendarRetry = retryDue(serviceStates[(int)Service::Calendar], nowTs);
  wake.trackingRetry = retryDue(serviceStates[(int)Service::Tracking], nowTs);
  wake.forceFetch = w.forceFetch;
  // Calendar links with their own interval: due ones bring the calendar download.
  wake.calendarOwnDue = icsLinksDue(false, nowTs, w.powerPlan.stepMin) != 0;
  wake.calendarServiceLinks = icsServiceLinks() != 0;
  for (int s = 0; s < SERVICE_COUNT; s++) {
    wake.lastOk[s] = serviceStates[s].lastOk;
    wake.intervalMin[s] = intervalOf(static_cast<Service>(s));
  }
  wake.flight.nextFlightStart = cal.nextFlight.start;
  wake.flight.calStart = liveFlight.calStart;
  wake.flight.calEnd = liveFlight.calEnd;
  wake.flight.depScheduled = liveFlight.depScheduled;
  wake.flight.depActual = liveFlight.depActual;
  wake.flight.arrScheduled = liveFlight.arrScheduled;
  wake.flight.arrActual = liveFlight.arrActual;
  wake.flight.lastFetch = liveFlight.lastFetch;
  wake.flight.requests = liveFlight.requests;
  wake.flight.valid = liveFlight.valid;
  wake.flight.finished = !strcmp(liveFlight.status, "Arrived") || !strcmp(liveFlight.status, "Canceled") ||
                         !strcmp(liveFlight.status, "Diverted");
  wake.flight.hasNumber = liveFlight.number[0] != '\0';
}

// What this wake does: the boxes on the screen, the wake plan, the personal widgets, the birthday
// and school holiday links, the picture of the day.
static void planWork(Wake& w) {
  w.infoClock = getLayout(box::CLOCK);
  w.infoEvent = getLayout(box::AGENDA);
  w.infoStocks = getLayout(box::STOCKS);
  w.infoOpenMeteo = getLayout(box::WEATHER);
  w.infoBambu = getLayout(box::PRINTER);
  w.infoTracking = getLayout(box::TRACKING);
  w.infoBattery = getLayout(box::STATUS);
  w.infoCalendar = getLayout(box::MONTH);

  w.nowTs = time(nullptr);
  const time_t nowTs = w.nowTs;
  followNextFlight(nowTs);
  // Daily update check at night (installs or only marks, see runNightCheck).
  w.otaNightDue = !otaPendingVerify && otaNightCheckDue(&w.otaTodayKey);

  fillWakeInputs(w);
  w.plan = planWake(w.wake);
  const WakePlan& plan = w.plan;

  w.eventIf = plan.event;
  w.stocksIf = plan.stocks;
  w.openMeteoIf = plan.weather;
  w.trackingIf = plan.tracking;
  w.calendarIf = plan.calendar;
  w.batteryIf = plan.battery;
  w.bambuIf = plan.bambu;
  w.bambuRetry = plan.bambuRetry;
  w.makerworldDue = plan.makerworld;
  w.flightStatusDue = plan.flightStatus;
  w.eventRedraw = plan.eventRedraw;
  w.ntpDue = plan.ntp;
  w.otaNightDue = plan.otaNight;
  w.needWiFi = plan.needWiFi;
  // Personal widgets: redraw when the date changed; the birthday link is read once a day.
  w.infoTasks = getLayout(box::TASKS);
  w.infoNote = getLayout(box::NOTE);
  w.infoBirthdays = getLayout(box::BIRTHDAYS);
  w.infoWaste = getLayout(box::WASTE);
  w.infoCountdown = getLayout(box::COUNTDOWN);
  const personal::Date today = localToday();
  w.todayNum = today.valid() ? personal::dayNumber(today) : 0;
  const long todayNum = w.todayNum;
  w.personalRedraw = todayNum && todayNum != personalDrawnDay &&
                     (w.infoTasks || w.infoNote || w.infoBirthdays || w.infoWaste || w.infoCountdown);
  if (todayNum && todayNum != tasksPurgedDay) {
    tasksPurgedDay = todayNum;
    purgeOldDoneTasks();  // also when only done tasks are left (they don't set USER_HAS_TASKS)
  }
  w.bdayHash = textHash(bday_url);
  w.bdayFeedDue = w.infoBirthdays && bday_url[0] && feedDue(bdayFeed, w.bdayHash, todayNum, 1, nowTs);
  if (w.bdayFeedDue && !plan.wifiBackoff) w.needWiFi = true;
  else w.bdayFeedDue = false;
  // School holidays: only for the month view, our feed for the state or the user's own link.
  const bool schoolSet = school_on && school::feedUrl(w.schoolUrl, sizeof(w.schoolUrl), OTA_REPO, holiday_state, school_url);
  w.schoolHash = schoolSet ? textHash(w.schoolUrl) : 0;
  // Only the list of the current state / link is drawn: switched off or changed, the old one goes.
  if (!keepFeedData(schoolFeed, schoolSet, w.schoolHash)) {
    if (schoolHolidays.count) {
      schoolHolidays = school::SchoolList();
      w.calendarIf = true;
    }
    dropFeedData(schoolFeed);
  }
  w.schoolFeedDue = schoolSet && w.infoCalendar && feedDue(schoolFeed, w.schoolHash, todayNum, 7, nowTs);
  if (w.schoolFeedDue && !plan.wifiBackoff) w.needWiFi = true;
  else w.schoolFeedDue = false;
  // The town's pickups, once a day (also without the box: the status bar's "Morgen: …"); a
  // removed or changed link drops the old list.
  w.wasteHash = textHash(waste_url);
  if (!keepFeedData(wasteFeed, waste_url[0] != '\0', w.wasteHash)) {
    if (wasteList.count) {
      wasteList = waste::List();
      w.wasteRedraw = true;
    }
    dropFeedData(wasteFeed);
  }
  w.wasteFeedDue = waste_url[0] && feedDue(wasteFeed, w.wasteHash, todayNum, 1, nowTs);
  if (w.wasteFeedDue && !plan.wifiBackoff) w.needWiFi = true;
  else w.wasteFeedDue = false;
  // The picture of the day: not stored, so every full redraw of its screen loads it; a new
  // day's picture from 06:00 brings a full redraw (PictureRules.h). A Wi-Fi backoff can't load
  // it: don't erase the last picture with a full refresh until the backoff is over.
  if (screenPicture) {
    const int pictureMinute = localMinuteOfDay(nowTs);
    if (picture::pictureDue(todayNum, pictureDay, pictureMinute, nowTs, pictureRetryAt) && !plan.wifiBackoff)
      fullRefresh = true;
    w.needPicture = fullRefresh && !plan.wifiBackoff;
    if (w.needPicture) w.needWiFi = true;
  }
  // The split picture: refresh every hour (its own retry/schedule time, separate from picture of the day).
  if (getLayout(box::PICTURE)) {
    const bool due = (splitRetryAt == 0) ? (splitDay == 0) : (nowTs >= splitRetryAt);
    if (due && !plan.wifiBackoff) fullRefresh = true;
    w.needSplit = fullRefresh && !plan.wifiBackoff;
    if (w.needSplit) w.needWiFi = true;
  }
  if (w.needWiFi) logKeepThisWake();  // stored for the diagnostics view (quiet clock wakes aren't)
  // A parcel delivered more than a day ago is still on screen: remove it without a download
  // (decided on the interval alone, before a Wi-Fi backoff).
  w.trackingRedraw = w.infoTracking && !w.trackingIf && trackingDropExpired();
  if (plan.wifiBackoff) DBGF("WiFi backoff: next attempt in %ld s", plan.backoffRemaining);
}

// The clock first, from the RTC, before the (slow) downloads: it changes within a few seconds of
// the minute. A full refresh draws it with everything else.
static void drawClockEarly(const Wake& w) {
  if (w.infoClock && !fullRefresh) {
    initDisplay(false);
    updatePartial(w.infoClock, updateClock);
    clockDrawnMinute = minuteNow();
    display.powerOff();  // the controller keeps its RAM for the next partial update
  }

  DBGF("Plan: printer %d (printing %d, before %d) weather %d stocks %d agenda %d month %d MakerWorld %d NTP %d full %d",
       w.bambuIf, isPrinting, previousIsPrinting, w.openMeteoIf, w.stocksIf, w.eventIf, w.calendarIf, w.makerworldDue,
       w.ntpDue, fullRefresh);
}

// The printer over MQTT: its result, the retry, and whether it counts as switched off.
static void downloadPrinter(const Wake& w) {
  const bool bambuOk = fetchBambu();
  // Not answering (usually switched off): one quick retry at the next wake, then ask again
  // after 10, 20, 40, then 60 minutes. A refused access code won't fix itself: no retry.
  pendingBambuRetry = !bambuOk && !bambuAuthRejected && !w.bambuRetry;
  if (bambuOk) {
    bambuFailures = 0;
    bambuRetryAfter = 0;
  } else {
    if (bambuFailures < 255) bambuFailures++;
    if (bambuFailures > 1) pendingBambuRetry = false;
    bambuRetryAfter = time(nullptr) + bambuBackoffSeconds(bambuFailures);
    DBGF("[Bambu] next try in %ld min", (long)(bambuBackoffSeconds(bambuFailures) / 60));
  }
  setProblem(PROBLEM_PRINTER_CODE, !bambuOk && bambuAuthRejected);
  // No answer is "switched off", not a problem (a printer is often off most of the day); after two in a row its box goes to a neighbour, redrawn from the store a second later.
  const bool off = !bambuOk && !bambuAuthRejected && bambuFailures >= 2;
  if (off != printerOff) {
    printerOff = off;
    DBGF("[Bambu] %s", off ? "switched off: its box goes to a neighbour" : "answers again: its box is back");
    redrawAll = true;
  }
  signalPrintTransition();
  forceUpdateStatusBar = true;
}

// The calendar links due now: those following the calendar's interval when it is due (or
// forced, or retried), the others by their own interval (CalendarLinks.h).
static void downloadCalendar(Wake& w) {
  // As WakePlan decides it (forced, retried, or by age), with the box counted as on the layout: a
  // dropped school list can ask for the month without a month or agenda box.
  const bool calendarDue = serviceDue(w.wake, Service::Calendar, true, w.wake.calendarRetry, true);
  const uint8_t serviceLinks = icsServiceLinks();
  const uint8_t readMask = icsLinksDue(calendarDue, w.nowTs, w.powerPlan.stepMin);
  if (readMask) {
    int failed = 0;
    const bool ok = fetchCalendarIcs(device_timezone, readMask, &failed);
    // The calendar's own age counts the links that follow its interval (all, when none does).
    const bool counts = (readMask & serviceLinks) || !serviceLinks;
    if (counts) {
      if (!afterFetch(Service::Calendar, ok, failed > 0, PROBLEM_CALENDAR)) w.eventIf = w.calendarIf = false;
    } else {
      setProblem(PROBLEM_CALENDAR, failed > 0);
      if (!ok && !fullRefresh) w.eventIf = w.calendarIf = false;
    }
  }
}

// Wi-Fi and the downloads that are due, in this order; Wi-Fi off again.
static void download(Wake& w) {
  if (!w.needWiFi) return;
  setCpuFrequencyMhz(cpuFullMhz);  // TLS at full speed: the radio is on for a shorter time
  const bool online = startWiFiReliable(wifi_ssid, wifi_pass);
  setProblem(PROBLEM_WIFI, !online);
  if (online) {
    otaWifiOk = true;
    wifiFailures = 0;
    initTime();

    if (w.bambuIf) downloadPrinter(w);
    // The data services: a failed download keeps the box's picture (afterFetch).
    if (w.openMeteoIf) w.openMeteoIf = afterFetch(Service::Weather, fetchWeatherDirect(), false, PROBLEM_WEATHER);
    if (w.stocksIf) {
      int failed = 0;
      const bool ok = fetchStocksDirect(&failed);
      w.stocksIf = afterFetch(Service::Stocks, ok, failed > 0, PROBLEM_STOCKS);
    }
    if ((w.eventIf || w.calendarIf) && hasIcsFeeds()) downloadCalendar(w);
    if (w.bdayFeedDue) {
      const bool ok = fetchBirthdayFeed(device_timezone);
      setProblem(PROBLEM_BIRTHDAYS, !ok);
      feedResult(bdayFeed, w.bdayHash, ok, w.todayNum, time(nullptr), 3600);  // a broken link: once an hour
      if (ok) w.personalRedraw = true;
    }
    if (w.schoolFeedDue) {
      school::SchoolList fresh;
      const bool ok = fetchSchoolHolidays(w.schoolUrl, device_timezone, fresh);
      if (school::apply(schoolHolidays, fresh, ok, w.schoolHash != schoolFeed.appliedHash)) w.calendarIf = true;
      // A failure: again after 6 hours, no problem mark (the month view keeps the last list).
      feedResult(schoolFeed, w.schoolHash, ok, w.todayNum, time(nullptr), 6 * 3600);
    }
    if (w.wasteFeedDue) {
      waste::List fresh;
      const bool ok = fetchWaste(waste_url, device_timezone, fresh);
      if (ok) {
        wasteList = fresh;
        w.wasteRedraw = true;
      }
      // A failure: again after 6 hours, no problem mark (the box keeps the last list).
      feedResult(wasteFeed, w.wasteHash, ok, w.todayNum, time(nullptr), 6 * 3600);
    }
    if (w.needPicture) {
      w.pictureBuf.reset(new (std::nothrow) uint8_t[picture::BYTES]);
      w.pictureOk = w.pictureBuf && fetchPicture(w.pictureBuf.get(), w.pictureMeta);
      if (!w.pictureBuf) DBG(F("[Picture] no memory for the picture"));
    }
    if (w.needSplit) {
      w.splitBuf.reset(new (std::nothrow) uint8_t[splitpicture::BYTES]);
      w.splitOk = w.splitBuf && fetchSplitPicture(w.splitBuf.get(), w.splitMeta);
      if (!w.splitBuf) DBG(F("[SplitPicture] no memory for the picture"));
      else if (w.splitOk && !saveCachedSplitPicture(w.splitBuf.get(), w.splitMeta))
        DBGF("[SplitPicture] cache write failed");
    }
    if (w.trackingIf) w.trackingIf = afterFetch(Service::Tracking, fetchTrackingDirect(), false, PROBLEM_TRACKING);
    if (w.flightStatusDue) {
      const bool ok = fetchFlightStatus(device_timezone);
      liveFlight.lastFetch = time(nullptr);  // also after a failure: tried again at the next interval
      liveFlight.requests++;
      setProblem(PROBLEM_FLIGHT, !ok);
      if (ok && w.infoEvent) w.eventRedraw = true;  // the new status right away
    }

    // After the printer: a print that just started shows the printer instead of MakerWorld.
    if (w.makerworldDue && !showPrintView()) {
      w.makerworldRedraw = fetchMakerWorldDirect();
      makerworldLastFetch = time(nullptr);  // also after a failure: a wrong id is tried hourly
      setProblem(PROBLEM_MAKERWORLD, !w.makerworldRedraw);
    }
    // The time is usually synced while the downloads ran; a due re-sync waits a little longer.
    const bool timeOk = waitForNtpSync(w.ntpDue ? 5000 : 1000);
    double clockOffS, clockAtSyncS;
    if (timeOk && lastNtpSync > REAL_TIME && ntpLastOffset(clockOffS, clockAtSyncS)) {
      const double sinceS = clockAtSyncS - (double)lastNtpSync;
      if (sinceS >= sleepdrift::MIN_ELAPSED_S) {
        const int32_t was = sleepDriftPpm;
        sleepDriftPpm = sleepdrift::updatePpm(sleepDriftPpm, clockOffS, sinceS);
        logPrintf("[Time] clock off by %+.1f s in %.1f h; sleep correction %ld ppm (was %ld)\n", clockOffS, sinceS / 3600,
                  (long)sleepDriftPpm, (long)was);
      }
    }
    if (timeOk) lastNtpSync = time(nullptr);
    if (timeOk || w.ntpDue) setProblem(PROBLEM_TIME, !timeOk);

    // Last, so the dashboard data is already fetched. An auto install restarts the board.
    if (w.otaNightDue && runNightCheck(w.otaTodayKey)) redrawAll = true;

  } else {
    DBG("WiFi failed: the screen keeps its content");
    wifiFailures = wifiFailures < 255 ? wifiFailures + 1 : 255;
    wifiRetryAfter = time(nullptr) + wifiBackoffSeconds(wifiFailures);  // 2, 4, 8, 16, 30 min
    if (!fullRefresh) w.openMeteoIf = w.stocksIf = w.eventIf = w.calendarIf = w.trackingIf = false;
    if (w.bambuIf) pendingBambuRetry = true;
  }
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
  setCpuFrequencyMhz(LOW_POWER_MHZ);
}

// Next full local hour for the hourly split-picture refresh; mktime normalizes DST/day rollover.
static time_t nextLocalHour(time_t now) {
  struct tm lt;
  if (now <= REAL_TIME || !localtime_r(&now, &lt)) return now + picture::RETRY_S;
  lt.tm_min = 0;
  lt.tm_sec = 0;
  lt.tm_hour += 1;
  const time_t next = mktime(&lt);
  // At a DST fall-back mktime can land in the past: never schedule a retry before now.
  return next > now ? next : now + picture::RETRY_S;
}

// The screen: everything with a full refresh, or each box whose data changed as a partial one.
static void drawScreen(Wake& w) {
  // The picture of the day: loaded, or the e-paper keeps the last one (only the clock is drawn)
  // and it is tried again in an hour; a screen just switched to says so instead.
  if (w.needPicture) {
    if (w.pictureOk) {
      pictureDay = w.todayNum;
      pictureRetryAt = 0;
    } else {
      pictureRetryAt = time(nullptr) + picture::RETRY_S;
      if (!w.screenChanged && pictureDay) fullRefresh = false;
    }
  }
  if (w.needSplit) {  // loaded or failed: try again on the next full local hour (:00)
    const time_t now = time(nullptr);
    splitRetryAt = nextLocalHour(now);
    if (w.splitOk) splitDay = w.todayNum ? w.todayNum : 1;
    else if (!w.screenChanged && splitDay) fullRefresh = false;
  }
  DBGF("Minute %d since the last full refresh", bootCount);
  // Without a status bar the problems are a mark in a corner, drawn over a widget: a change of
  // them is drawn with a full refresh (rare), not as a partial window.
  if (!w.infoBattery && problems != problemsShown && !fullRefresh) fullRefresh = true;
  w.splitShown = w.splitOk;
  // A full refresh clears the e-paper: with no fresh download this wake, redraw the last loaded
  // picture from flash so a skipped Wi-Fi wake or a failed fetch never erases it with the
  // "not loaded" message (that message is only for a box that has never had a picture).
  if (fullRefresh && getLayout(box::PICTURE) && !w.splitShown) {
    if (!w.splitBuf) w.splitBuf.reset(new (std::nothrow) uint8_t[splitpicture::BYTES]);
    w.splitShown = w.splitBuf && loadCachedSplitPicture(w.splitBuf.get(), w.splitMeta);
    DBGF("[SplitPicture] %s", w.splitShown ? "showing cached picture" : "no picture loaded yet");
  }
  // A full refresh clears the whole screen: every box comes back, the ones not fetched in this wake
  // from the store (weather, stocks and the printer are kept in sleep memory too).
  if (fullRefresh) w.openMeteoIf = w.stocksIf = w.eventIf = w.calendarIf = w.trackingIf = w.makerworldRedraw = true;
  // The printer while printing and 5 minutes after, MakerWorld's counters otherwise.
  const bool printView = showPrintView();
  if (w.bambuIf || w.makerworldRedraw) printViewOnScreen = printView;
  // The status bar's "Morgen: Gelbe Tonne" appeared (18:00) or went: the bar is redrawn.
  char wasteNote[96];
  wasteNoteNow(wasteNote, sizeof(wasteNote));
  if (textHash(wasteNote) != wasteNoteShown) forceUpdateStatusBar = true;

  initDisplay(fullRefresh);  // does nothing if the clock was drawn early
  if (fullRefresh) {
    DBG(F("Full refresh"));

    // "Updated to" after an update restart stays at least OTA_DONE_SCREEN_MS.
    while (otaUpdatedShownAt && millis() - otaUpdatedShownAt < OTA_DONE_SCREEN_MS) delay(50);

    display.setFullWindow();
    canvas().fillScreen(GxEPD_WHITE);
    display.firstPage();

    setSplitPicture(w.splitShown ? w.splitBuf.get() : nullptr, w.splitMeta);
    FullScreenParts parts;
    parts.printer = w.bambuIf || w.makerworldRedraw;
    parts.printView = printView;
    parts.weather = w.openMeteoIf;
    parts.agenda = w.eventIf || w.eventRedraw;
    parts.stocks = w.stocksIf;
    parts.month = w.calendarIf;
    parts.tracking = w.trackingIf || w.trackingRedraw;
    do {
      if (screenPicture) {  // the picture under the clock's box
        if (w.pictureOk) drawPicture(w.pictureBuf.get(), w.pictureMeta);
        else drawSparseStringCentered(&Heading_22, 400, 220, tr(i18n::S::PictureLater), GxEPD_BLACK);
      }
      drawFullScreen(parts);
    } while (display.nextPage());
    personalDrawnDay = w.todayNum;

    DBG(F("Finish full"));
  } else {
    DBG(F("Partial refresh"));
    // Each box whose data changed, in this order (the clock was drawn before the downloads: again
    // only if the minute changed meanwhile). A box not on the layout (nullptr) is skipped.
    const struct {
      LayoutItem* box;
      bool due;
      void (*draw)(LayoutItem*);
    } redraws[] = {
        {w.infoClock, clockDrawnMinute != minuteNow(), updateClock},
        {w.infoOpenMeteo, w.openMeteoIf, weatherWidget},
        {w.infoBambu, w.bambuIf || w.makerworldRedraw, printView ? bambuWidget : makerWorldWidget},
        {w.infoEvent, w.eventIf || w.eventRedraw, gCalWidget},
        {w.infoStocks, w.stocksIf, stockWidget},
        {w.infoCalendar, w.calendarIf, drawCalendar},
        {w.infoTracking, w.trackingIf || w.trackingRedraw, trackingWidget},
        {w.infoBattery, w.batteryIf || forceUpdateStatusBar || problems != problemsShown, drawStatus},
        {w.infoTasks, w.personalRedraw, tasksWidget},
        {w.infoNote, w.personalRedraw, noteWidget},
        {w.infoBirthdays, w.personalRedraw, birthdaysWidget},
        {w.infoWaste, w.personalRedraw || w.wasteRedraw, wasteWidget},
        {w.infoCountdown, w.personalRedraw, countdownWidget},
    };
    for (const auto& r : redraws)
      if (r.due && r.box) updatePartial(r.box, r.draw);
    if (w.personalRedraw) personalDrawnDay = w.todayNum;
  }
}

// The end: a double tap during the wake, the update confirmation, the next wake, sleep.
[[noreturn]] static void finishWake(Wake& w) {
  const power::Plan& powerPlan = w.powerPlan;
  // A double tap while the dashboard was refreshing: open the update screen now. A tap may still
  // be waiting for its second tap.
  unsigned long tapWait = millis();
  while (buttonBusy && millis() - tapWait < BUTTON_DOUBLE_TAP_MS + 200UL) delay(10);
  if (buttonMailbox == ButtonEvent::DoubleTap) {
    buttonMailbox = ButtonEvent::None;
    runUpdateSession(OtaTrigger::DoubleTap);
    redrawAll = true;
  }

  // A freshly installed firmware: confirm it now that Wi-Fi and the display worked (or roll back).
  otaConfirmIfPending();

  // A tap at night: the morning still gets its full refresh; with the sleep screen the day
  // screen stays NIGHT_TAP_MIN minutes, then the night wake draws the sleep screen again.
  const bool tapAtNight = powerPlan.night && w.buttonWoke && sleep_on;
  if (powerPlan.night) nightShown = !tapAtNight;
  bootCount = (uint16_t)((bootCount + powerPlan.stepMin) % 10080);  // minutes (multiple of every interval)
  // Repeated at the end: after a deep-sleep wake the USB monitor misses the first lines.
  DBGF("Finished wake %d: firmware %s (build %d, %s), awake %lu ms", bootCount, FW_VERSION, FW_BUILD, FW_VARIANT, millis());

  // Next wake: on the next wall-clock boundary of the interval (every 5 min: :00, :05, ...), or at
  // the end of the quiet hours after a tap at night.
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec <= REAL_TIME) DBG(F("Time not set, sleeping 60s"));
  uint64_t sleep_us = powerPlan.night
                          ? nightSleepNow(powerPlan.stepMin)
                          : (uint64_t)power::alignedSleepMicros(tv.tv_sec, tv.tv_usec, powerPlan.stepMin, WAKE_AFTER_MINUTE_MS);
  if (tapAtNight) {
    const uint64_t back = (uint64_t)NIGHT_TAP_MIN * 60 * 1000000ULL;
    if (back < sleep_us) sleep_us = back;
  }
  if (redrawAll) sleep_us = 1000000ULL;  // redraw the dashboard right away
  DBGF("Done after %lu ms, next wake in %llu s", millis(), sleep_us / 1000000ULL);

  bool nextBootIsFullRefresh = (bootCount % (60 * 24) == 0);
  sleepNow(sleep_us, true, nextBootIsFullRefresh, fullRefresh || problems != w.problemsAtStart);
}

[[noreturn]] void sleepUntilButton() { sleepNow(0, true, true, true); }

// One wake: boot checks, button, update requests, plan (WakePlan), Wi-Fi + fetches, drawing, sleep.
void appSetup() {
  Wake w;
  startWake(w);
  loadSettings(w);
  if (startedSetup(w)) return;
  if (buttonAndUpdates(w)) return;

  // Not set up yet (no Wi-Fi): the setup hotspot.
  if (!wifi_ssid[0] || !wifi_pass[0]) {
    startAP();
    return;
  }
  DBG(F("--- dashboard wake ---"));

  chooseScreen(w);
  planPower(w);
  criticalOrNight(w);
  planWork(w);
  drawClockEarly(w);
  download(w);
  drawScreen(w);
  finishWake(w);
}



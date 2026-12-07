#pragma once
// The device's settings (stage 7b, own code): what the setup app edits, kept in NVS
// (src/core/ConfigManager.cpp). Fixed-size buffers: no heap use across the many short wakes.
// Also the screen language's text lookup tr().
#include "configure.h"
#include "src/hardware/EpaperDriver.h"
#include "src/i18n/Strings.h"
#include <Arduino.h>
#include <cstring>

// ---- Buffer sizes (with the terminating zero) ----
constexpr unsigned CFG_WIFI_SSID_MAX = 33;      // 802.11: up to 32 bytes
constexpr unsigned CFG_WIFI_PASS_MAX = 65;      // WPA2: up to 64 characters
constexpr unsigned CFG_MQTT_IP_MAX = 64;        // the printer: an address or a local name
constexpr unsigned CFG_MQTT_SN_MAX = 65;        // its serial number
constexpr unsigned CFG_MQTT_PASS_MAX = 65;      // its LAN access code
constexpr unsigned CFG_PRINTER_NAME_MAX = 24;   // the printer widget's title
constexpr unsigned CFG_TIMEZONE_MAX = 65;       // a POSIX rule ("CET-1CEST,M3.5.0,M10.5.0/3")
constexpr unsigned CFG_WEATHER_LOC_MAX = 65;    // "City", "City, CC" or "lat, lon"
constexpr unsigned CFG_STOCKS_MAX = 201;        // up to 5 "SYMBOL" or "SYMBOL:Label", comma-separated
constexpr unsigned CFG_ICS_URL_MAX = 257;       // a calendar link
constexpr unsigned CFG_CAL_TITLE_MAX = 128;     // a calendar entry's title
constexpr unsigned CFG_MW_UID_MAX = 24;         // MakerWorld user id
constexpr unsigned CFG_PKGE_KEY_MAX = 96;       // PKGE API key
constexpr unsigned CFG_ADB_KEY_MAX = 96;        // RapidAPI key (AeroDataBox)
constexpr unsigned CFG_LAYOUT_MAX = 16;         // template key
constexpr unsigned CFG_LAYOUT_BOXES_MAX = 200;  // own layout (src/layout/BoxLayout.h)
constexpr unsigned CFG_DEVICE_NAME_MAX = 33;    // "Küche": app header and <name>.local
constexpr int ICS_MAX_FEEDS = 3;                // calendar links

// ---- Network and printer ----
extern char wifi_ssid[CFG_WIFI_SSID_MAX], wifi_pass[CFG_WIFI_PASS_MAX];
extern char mqtt_ip[CFG_MQTT_IP_MAX], mqtt_sn[CFG_MQTT_SN_MAX], mqtt_pass[CFG_MQTT_PASS_MAX];
extern uint16_t mqtt_port;
extern char printer_name[CFG_PRINTER_NAME_MAX];
// Stage 8: the widget (key, e.g. "weather") that takes a switched-off printer's box; "" = automatic.
constexpr unsigned CFG_PRINTER_MERGE_MAX = 12;
extern char printer_merge[CFG_PRINTER_MERGE_MAX];
// Stage 8: what an idle printer's box shows with a MakerWorld id (prnlayout::IDLE_MAKERWORLD / IDLE_PRINTER).
extern uint8_t printer_idle;

// ---- Data sources ----
extern char device_timezone[CFG_TIMEZONE_MAX];
extern char weather_location[CFG_WEATHER_LOC_MAX];
extern char stock_symbols[CFG_STOCKS_MAX];
extern char ics_urls[ICS_MAX_FEEDS][CFG_ICS_URL_MAX];
extern char bday_url[CFG_ICS_URL_MAX];  // the birthday calendar link (stage 4)
extern char waste_url[CFG_ICS_URL_MAX];  // stage 10: the town's pickup calendar (a secret like the links)
// Stage 8, per calendar link: a name ("Familie", "Arbeit"; "" = "Kalender 1") and how often it is
// read (icslinks::EVERY_CALENDAR / EVERY_3H / EVERY_MORNING, src/services/CalendarLinks.h).
constexpr unsigned CFG_ICS_NAME_MAX = 21;  // 20 characters
extern char ics_names[ICS_MAX_FEEDS][CFG_ICS_NAME_MAX];
extern uint8_t ics_every[ICS_MAX_FEEDS];
extern char makerworld_uid[CFG_MW_UID_MAX];
extern char pkge_api_key[CFG_PKGE_KEY_MAX];
extern char aerodatabox_key[CFG_ADB_KEY_MAX];
// Stage 7: the Bundesland for holidays ("" = off), school holidays and their link ("" = our feed
// for the state), which calendar links mark the month (bit i = link i), calendar birthdays.
extern char holiday_state[4];
extern bool holidays_on, school_on;
extern char school_url[CFG_ICS_URL_MAX];
extern uint8_t ics_month_mask;
extern bool cal_birthdays;
// Stage 8: each data type's refresh interval in minutes (datastore::INTERVAL_CHOICES), in the order
// of `Service` (src/core/ServiceState.h): weather, stocks, calendar, parcels. The clock interval caps it.
extern uint16_t data_interval[4];

inline bool hasIcsFeeds() {
  for (const auto& url : ics_urls)
    if (url[0]) return true;
  return false;
}

// ---- Screen ----
extern char layout_template[CFG_LAYOUT_MAX];     // "classic", "planner", ... or "custom" (layout_boxes)
extern char layout_boxes[CFG_LAYOUT_BOXES_MAX];  // the own layout's boxes (stage 5)
extern uint16_t widget_show_mask;                // the widgets switched on (layouts::widgetBit)
// Stage 8 part C, several screens (src/core/Screens.h): screen 1 is the layout above; screens 2-4 a
// ready-made template key ("planner"), own boxes ("v1;..."), or "privacy" (the privacy screen; build
// 89's "sleep" reads as it). Each a time window "HH:MM-HH:MM" ("" = none), separated by ';' in
// screen_windows. A tap shows the next screen; it stays until the next tap or a window starts or ends.
// screen_count 1 = one screen, as before stage 8.
extern uint8_t screen_count;
extern char screen_layout[3][CFG_LAYOUT_BOXES_MAX];
constexpr unsigned CFG_SCREEN_WINDOWS_MAX = 48;
extern char screen_windows[CFG_SCREEN_WINDOWS_MAX];
extern bool sleep_on;  // the night quiet hours show the sleep screen (stage 8; on by default since build 93)
constexpr unsigned CFG_SCREEN_NAME_MAX = 21;  // build 90: a name per screen ("Morgens", "Privat")
extern char screen_names[4][CFG_SCREEN_NAME_MAX];
extern bool picture_on;  // part D: the privacy screen shows the picture of the day (default on)
// Stage 9: the profile applied or saved last (src/core/Profiles.h: 1-5 built-in, 11-15 own, 0 none)
// and the hash of its look then (a different look now: "(geändert)").
extern uint8_t profile_active;
extern uint32_t profile_sig;
// Stage 9: gift mode ("Neu einrichten", src/core/GiftMode.h): pending until a WLAN is saved, and the greeting.
constexpr unsigned CFG_GIFT_MSG_MAX = 181;
extern bool gift_pending;
extern char gift_msg[CFG_GIFT_MSG_MAX];
extern bool clock_24h;
extern char device_name[CFG_DEVICE_NAME_MAX];
// Which personal widgets have content (NVS, so a wake needn't open the file system to know).
extern uint8_t user_content;
constexpr uint8_t USER_HAS_TASKS = 0x01, USER_HAS_NOTE = 0x02, USER_HAS_BIRTHDAYS = 0x04, USER_HAS_COUNTDOWNS = 0x08;

// ---- Power (stage 6, src/core/PowerPlan.h) ----
extern uint8_t clock_interval;           // minutes between clock wakes
extern bool quiet_on;                    // night quiet hours
extern uint16_t quiet_from, quiet_to;    // minutes of the day (equal: none)
extern uint16_t battery_mah;             // for the battery estimate

// ---- Language (NVS "lang": "de", the default, or "en") ----
extern i18n::Lang ui_lang;
inline const char* tr(i18n::S key) { return i18n::text(key, ui_lang); }

#pragma once
// The data the services fetch and the widgets draw (stage 7b, own code). Plain C++ (no Arduino), so
// the parsers that fill it are tested on the PC (tests/host/test_service_parsers.cpp). CalEvents,
// TrackingItem and LiveFlight are kept in RTC memory between wakes (set up again at every restart,
// so their layout may change from build to build).
#include <cstdint>
#include <ctime>

constexpr int MAXWEATHERDAYS = 7;
constexpr int MAX_STOCKS = 5;
constexpr int MAX_TRACKING = 5;
constexpr unsigned DATA_TITLE_MAX = 128;  // = CFG_CAL_TITLE_MAX (checked in Widgets.h)

struct StockItem {
  char name[52];  // the own label, or the symbol without a leading ^
  float price;
  float dayLow;
  float dayHigh;
  float prevClose;
};

struct TrackingItem {
  char trackNumber[40];
  int status;            // PKGE status: 3 in transit, 4 at a pickup point, 5 delivered, 6/7 problem, 8 out for delivery
  time_t lastDate;       // the latest checkpoint
  time_t estDelivery;    // estimated delivery, 0 = unknown
};

// The next flight from the calendar and its live status (AeroDataBox).
struct LiveFlight {
  char number[12];       // "TS399", from the calendar title
  char title[DATA_TITLE_MAX];
  time_t calStart;       // departure in the calendar (identifies the flight)
  time_t calEnd;         // end of the calendar entry (expected landing without live data)
  time_t lastFetch;
  uint8_t requests;      // requests made for this flight (capped)
  bool valid;            // live data received
  char status[20];       // Expected, CheckIn, Boarding, Departed, Delayed, Arrived, Canceled, Diverted, ...
  time_t depScheduled, depActual;  // UTC; "actual" = revised or runway time when known, else 0
  time_t arrScheduled, arrActual;
  char depGate[8];
  char depTerminal[8];
};

struct CalEventItem {
  char title[DATA_TITLE_MAX];
  time_t start;
  time_t end;
  bool allDay;
  uint8_t link;  // the calendar link it came from (0-2; stage 8: kept per link, CalendarLinks.h)
};

// Calendar entries by start: the agenda's order (equal starts keep their order of arrival).
inline bool startsBefore(const CalEventItem& a, const CalEventItem& b) { return a.start < b.start; }

struct CalEvents {
  int daysWithEvents[31];
  int daysCount;
  CalEventItem next24hEvents[10];  // today and tomorrow, by start
  int eventCount;
  CalEventItem nextFlight;  // the earliest flight not over yet within 7 days; start == 0: none
};

struct WeatherDay {
  float temp_max;
  float temp_min;
  int weather_code;  // WMO code (Open-Meteo)
  uint32_t icon;     // Material Design Icons code point (MDI_80_Sparse)
  // Stage 8 (C8):
  int8_t rainChance;          // % (precipitation probability max), -1 = unknown
  float uv;                   // UV index max
  int16_t sunrise, sunset;    // minutes of the day (local), -1 = unknown
};

// The weather now (stage 8, C8: Open-Meteo "current").
struct WeatherNow {
  bool valid;
  float temp, feels, dew, wind;  // °C, °C, °C, km/h
  float gust;                    // km/h (build 91)
  int16_t windDir;               // degrees (from), 0 = north
  int8_t humidity, cloud;        // %
  int code;                      // WMO code
  uint32_t icon;
};

struct WeatherData {
  WeatherDay day[MAXWEATHERDAYS];
  int count;
  WeatherNow now;  // stage 8
};

struct MakerWorld {
  int likes;
  int downloads;
  int prints;
  int collections;
  int boosts;
  bool available;
};

// A place from the weather search (setup app).
struct PlaceResult {
  char name[65];    // "Berlin, DE": what goes into the weather setting
  char detail[96];  // "Berlin, Brandenburg, Deutschland"
};

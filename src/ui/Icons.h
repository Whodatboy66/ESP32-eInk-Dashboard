#pragma once
// The icons the widgets draw: Material Design Icons code points (stage 7b, own list). They must be
// in MDI_22_Sparse (tools/fonts/fonts.txt); weather icons (80 px) are in src/services/ServiceParsers.h.
#include <cstdint>

// Printer
constexpr uint32_t MDI_FAN_COOLING = 0xF1797;
constexpr uint32_t MDI_FAN_EXHAUST = 0xF0D43;
constexpr uint32_t MDI_FAN_AUX = 0xF0210;
constexpr uint32_t MDI_HUMIDITY = 0xF058E;
constexpr uint32_t MDI_THERMOMETER = 0xF050F;
constexpr uint32_t MDI_CLOCK = 0xF1452;
constexpr uint32_t MDI_LAYERS = 0xF0328;
constexpr uint32_t MDI_BED = 0xF0697;
constexpr uint32_t MDI_NOZZLE = 0xF0E5B;
constexpr uint32_t MDI_SPOOL = 0xF1294;
constexpr uint32_t MDI_PRINT_ON = 0xF0E5B;  // status bar: printing (the nozzle)
constexpr uint32_t MDI_POWER_ON = 0xF06A5;
constexpr uint32_t MDI_POWER_OFF = 0xF06A6;
// Status bar and problems
constexpr uint32_t MDI_ALERT = 0xF0026;
// Stage 8 (C8), the weather box: details and small weather icons (MDI_22_Sparse).
constexpr uint32_t MDI_WIND = 0xF059D;         // weather-windy
constexpr uint32_t MDI_SUNRISE = 0xF059C;      // weather-sunset-up
constexpr uint32_t MDI_SUNSET = 0xF059B;       // weather-sunset-down
constexpr uint32_t MDI_UMBRELLA = 0xF054A;
constexpr uint32_t MDI_WATER = 0xF058C;        // dew point
constexpr uint32_t MDI_UV = 0xF05A8;           // white-balance-sunny
constexpr uint32_t MDI_CLOUDY = 0xF0590;       // weather-cloudy (cloud cover)
constexpr uint32_t MDI_BATTERY_FULL = 0xF0079;
constexpr uint32_t MDI_BATTERY_10 = 0xF007A;  // ... MDI_BATTERY_10 + 8 = battery-90
// Stocks
constexpr uint32_t MDI_ARROW_UP = 0xF0737;
constexpr uint32_t MDI_ARROW_DOWN = 0xF072E;
constexpr uint32_t MDI_EQUAL = 0xF01FC;
// Parcels
constexpr uint32_t MDI_PACKAGE = 0xF053E;
constexpr uint32_t MDI_TRUCK = 0xF0788;
constexpr uint32_t MDI_PACKAGE_DELIVERED = 0xF1B52;

#pragma once
// The icons the widgets draw: Material Design Icons code points (stage 7b, own list). They must be
// in MDI_22_Sparse (tools/fonts/fonts.txt, checked by tests/host/test_icon_coverage.cpp); the weather
// icons are svc::weatherIcon() in src/services/ServiceParsers.h.
#include <cstdint>

// Printer
constexpr uint32_t MDI_HUMIDITY = 0xF058E;
constexpr uint32_t MDI_THERMOMETER = 0xF050F;
constexpr uint32_t MDI_CLOCK = 0xF1452;
constexpr uint32_t MDI_LAYERS = 0xF0328;
constexpr uint32_t MDI_BED = 0xF0697;
constexpr uint32_t MDI_NOZZLE = 0xF0E5B;
constexpr uint32_t MDI_PRINT_ON = 0xF0E5B;  // status bar: printing (the nozzle)
// Status bar and problems
constexpr uint32_t MDI_ALERT = 0xF0026;
constexpr uint32_t MDI_BATTERY_FULL = 0xF0079;
constexpr uint32_t MDI_BATTERY_10 = 0xF007A;  // ... MDI_BATTERY_10 + 8 = battery-90
// The weather box's details.
constexpr uint32_t MDI_WIND = 0xF059D;         // weather-windy
constexpr uint32_t MDI_SUNRISE = 0xF059C;      // weather-sunset-up
constexpr uint32_t MDI_SUNSET = 0xF059B;       // weather-sunset-down
constexpr uint32_t MDI_UMBRELLA = 0xF054A;
constexpr uint32_t MDI_WATER = 0xF058C;        // dew point
constexpr uint32_t MDI_UV = 0xF05A8;           // white-balance-sunny
constexpr uint32_t MDI_CLOUDY = 0xF0590;       // weather-cloudy (cloud cover)
// Stocks
constexpr uint32_t MDI_ARROW_UP = 0xF0737;
constexpr uint32_t MDI_ARROW_DOWN = 0xF072E;
constexpr uint32_t MDI_EQUAL = 0xF01FC;
// Parcels
constexpr uint32_t MDI_PACKAGE = 0xF053E;
constexpr uint32_t MDI_TRUCK = 0xF0788;
constexpr uint32_t MDI_PACKAGE_DELIVERED = 0xF1B52;
// Waste collection (stage 10)
constexpr uint32_t MDI_BIN = 0xF0A79;          // trash-can: Restmüll
constexpr uint32_t MDI_BIN_OUTLINE = 0xF0A7A;  // trash-can-outline: another pickup (Sperrmüll, …)
constexpr uint32_t MDI_LEAF = 0xF032A;         // Bio
constexpr uint32_t MDI_NEWSPAPER = 0xF0395;    // Papier
constexpr uint32_t MDI_RECYCLE = 0xF139D;      // recycle-variant: Gelbe Tonne / Wertstoffe
constexpr uint32_t MDI_BOTTLE = 0xF1310;       // Glas

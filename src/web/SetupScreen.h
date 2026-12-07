#pragma once
// The e-paper screens of setup mode (stage 5): how to reach the setup app.

// Hotspot: network name, password, a Wi-Fi QR code (join by camera), the address.
void drawSetupScreenAp(const char* ssid, const char* password, const char* title = nullptr);
// Stage 9: the gift screen (src/widgets/GiftScreen.h) on the display, with a full refresh.
void showGiftScreen(const char* greeting);
// Home network: the address (name.local and IP), a QR code of it, and the code to type in.
void drawSetupScreenHome(const char* hostName, const char* ip, const char* code);

// Draws a QR code of `text` (top-left x, y) no larger than maxSize pixels, quiet zone included.
// Returns the size drawn, 0 if the text doesn't fit.
int drawQrCode(const char* text, int x, int y, int maxSize);
// Stage 9 part C: the Wi-Fi QR text of a hotspot ("WIFI:T:WPA;S:…;P:…;;"); the SVG form for the app's
// quick-start card is src/ui/QrSvg.h.
#include <stddef.h>
void hotspotQrText(const char* ssid, const char* password, char* out, size_t cap);

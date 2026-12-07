#pragma once
// The gift screen (stage 9 part B): a frame with a bow drawn from shapes (original, no bitmap), the
// greeting large in the middle, "Antippen zum Starten" below. Drawn once by "Neu einrichten"; the
// e-paper keeps it without power. greeting: empty = "Willkommen!".
void drawGiftScreen(const char* greeting);

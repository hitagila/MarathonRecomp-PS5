#pragma once

// The console's CPU and SoC temperatures in degrees C, -1 where unknown.
// A title is refused these readings, so the first call starts a thread that,
// while the debug overlay is shown, sends the embedded helper payload
// (ps5/tempd) to elfldr and asks it once a second. Returns the last reading.
void PS5Temps_Get(int* cpuCelsius, int* socCelsius);

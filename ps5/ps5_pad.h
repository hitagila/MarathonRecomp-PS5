#pragma once

// Opens the initial user's controller and attaches it to SDL as a virtual
// DualSense. Call after SDL_InitSubSystem(SDL_INIT_GAMEPAD).
void PS5Pad_Attach();

// True while the debug overlay is shown; pressing L3+R3 together toggles it.
bool PS5Pad_DebugOverlayEnabled();

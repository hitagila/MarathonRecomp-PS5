// PS5 controller input: the initial user's DualSense, read with scePad and fed
// to SDL as a virtual gamepad (SDL has no PS5 joystick driver). The game's
// SDL gamepad code sees an ordinary DualSense, so prompts, rumble and the
// light bar go through its existing paths.
// Pad layout and button bits follow ps5-payload-dev/SDL's PS5 joystick driver.

#include "ps5_pad.h"

#include <os/logger.h>
#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <cstring>

namespace
{
struct PadData
{
    uint32_t buttons;
    uint8_t lx, ly, rx, ry;
    uint8_t l2, r2;
    uint16_t padding;
    float quat[4];
    float velocity[3];
    float acceleration[3];
    uint8_t touch[24];
    uint8_t connected;
    uint64_t timestamp;
    uint8_t ext[16];
    uint8_t count;
    uint8_t unknown[15];
    uint8_t slack[64]; // in case the system writes a newer, larger layout
};

struct PadVibration
{
    uint8_t large;
    uint8_t small;
};

struct PadColor
{
    uint8_t r, g, b, a;
};

enum : uint32_t
{
    BTN_L3 = 0x2,
    BTN_R3 = 0x4,
    BTN_OPTIONS = 0x8,
    BTN_UP = 0x10,
    BTN_RIGHT = 0x20,
    BTN_DOWN = 0x40,
    BTN_LEFT = 0x80,
    BTN_L1 = 0x400,
    BTN_R1 = 0x800,
    BTN_TRIANGLE = 0x1000,
    BTN_CIRCLE = 0x2000,
    BTN_CROSS = 0x4000,
    BTN_SQUARE = 0x8000,
    BTN_TOUCH_PAD = 0x100000,
};
}

extern "C"
{
int sceUserServiceInitialize(void*);
int sceUserServiceGetInitialUser(int* userId);
int scePadInit(void);
int scePadOpen(int userId, int type, int index, void* param);
int scePadReadState(int handle, PadData* data);
int scePadSetVibrationMode(int handle, int mode);
int scePadSetVibration(int handle, const PadVibration* vibration);
int scePadSetLightBar(int handle, const PadColor* color);
}

static int g_padHandle = -1;
static SDL_JoystickID g_joystickId = 0;
static std::atomic<bool> g_debugOverlay{ false };

static Sint16 StickAxis(uint8_t value)
{
    int v = (int(value) - 128) * 256;
    return Sint16(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

static Sint16 TriggerAxis(uint8_t value)
{
    return Sint16(int(value) * 32767 / 255);
}

static void SDLCALL PadUpdate(void*)
{
    SDL_Joystick* joystick = SDL_GetJoystickFromID(g_joystickId);
    if (!joystick || g_padHandle < 0)
        return;

    PadData pad{};
    if (scePadReadState(g_padHandle, &pad) != 0)
        return;

    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, StickAxis(pad.lx));
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTY, StickAxis(pad.ly));
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTX, StickAxis(pad.rx));
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHTY, StickAxis(pad.ry));
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, TriggerAxis(pad.l2));
    SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, TriggerAxis(pad.r2));

    static const struct { uint32_t bit; SDL_GamepadButton button; } map[] = {
        { BTN_CROSS, SDL_GAMEPAD_BUTTON_SOUTH },
        { BTN_CIRCLE, SDL_GAMEPAD_BUTTON_EAST },
        { BTN_SQUARE, SDL_GAMEPAD_BUTTON_WEST },
        { BTN_TRIANGLE, SDL_GAMEPAD_BUTTON_NORTH },
        { BTN_TOUCH_PAD, SDL_GAMEPAD_BUTTON_BACK }, // the 360's Back button
        { BTN_OPTIONS, SDL_GAMEPAD_BUTTON_START },
        { BTN_L3, SDL_GAMEPAD_BUTTON_LEFT_STICK },
        { BTN_R3, SDL_GAMEPAD_BUTTON_RIGHT_STICK },
        { BTN_L1, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER },
        { BTN_R1, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER },
        { BTN_UP, SDL_GAMEPAD_BUTTON_DPAD_UP },
        { BTN_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN },
        { BTN_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT },
        { BTN_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT },
    };
    for (const auto& m : map)
        SDL_SetJoystickVirtualButton(joystick, m.button, (pad.buttons & m.bit) != 0);

    // L3+R3 toggles the debug overlay, once per press of the pair.
    static bool comboHeld = false;
    bool combo = (pad.buttons & (BTN_L3 | BTN_R3)) == (BTN_L3 | BTN_R3);
    if (combo && !comboHeld)
        g_debugOverlay = !g_debugOverlay;
    comboHeld = combo;
}

bool PS5Pad_DebugOverlayEnabled()
{
    return g_debugOverlay;
}

static bool SDLCALL PadRumble(void*, Uint16 low, Uint16 high)
{
    PadVibration vibration{ uint8_t(low >> 8), uint8_t(high >> 8) };
    return g_padHandle >= 0 && scePadSetVibration(g_padHandle, &vibration) == 0;
}

static bool SDLCALL PadSetLED(void*, Uint8 r, Uint8 g, Uint8 b)
{
    PadColor color{ r, g, b, 255 };
    return g_padHandle >= 0 && scePadSetLightBar(g_padHandle, &color) == 0;
}

void PS5Pad_Attach()
{
    int result = sceUserServiceInitialize(nullptr);
    if (result != 0 && result != int(0x80960003)) // already initialised
        LOGFN_ERROR("sceUserServiceInitialize: 0x{:08x}", unsigned(result));

    int userId = -1;
    if ((result = sceUserServiceGetInitialUser(&userId)) != 0)
    {
        LOGFN_ERROR("sceUserServiceGetInitialUser: 0x{:08x}", unsigned(result));
        return;
    }

    if ((result = scePadInit()) != 0)
        LOGFN_ERROR("scePadInit: 0x{:08x}", unsigned(result));

    g_padHandle = scePadOpen(userId, 0, 0, nullptr);
    if (g_padHandle < 0)
    {
        LOGFN_ERROR("scePadOpen(user {}): 0x{:08x}", userId, unsigned(g_padHandle));
        return;
    }
    scePadSetVibrationMode(g_padHandle, 2);

    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.vendor_id = 0x054C;  // Sony
    desc.product_id = 0x0CE6; // DualSense
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_TOUCHPAD + 1;
    desc.name = "DualSense Wireless Controller";
    desc.Update = PadUpdate;
    desc.Rumble = PadRumble;
    desc.SetLED = PadSetLED;

    g_joystickId = SDL_AttachVirtualJoystick(&desc);
    if (g_joystickId == 0)
        LOGFN_ERROR("SDL_AttachVirtualJoystick: {}", SDL_GetError());
    else
        LOGFN("PS5 pad attached: user {}, handle {}", userId, g_padHandle);
}

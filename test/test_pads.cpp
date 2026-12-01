// test_pads.cpp - JPOG85 controller test harness (runs under Wine / Windows, no game needed).
// 1) SDL mapping coverage for known knock-off PS2/PS3-style USB pads (Windows DirectInput GUIDs) + HIDAPI PS3 driver check.
// 2) End-to-end: virtual "TEEM"-like pad with NO known layout -> our fallback mapping -> XInput state the mod reads.
// 3) End-to-end: virtual PlayStation-style gamepad -> XInput state.
#include <windows.h>
#include <xinput.h>
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include "../src/sdl_pad.h"
#include "../src/config.h"

namespace modlog { void Line(const char* f, ...) { va_list a; va_start(a, f); printf("  [log] "); vprintf(f, a); printf("\n"); va_end(a); } }
namespace config { static Config c; const Config& Get() { return c; } }

static int g_fail = 0, g_pass = 0;
#define CHECK(cond, what) do { if (cond) { ++g_pass; printf("PASS  %s\n", what); } else { ++g_fail; printf("FAIL  %s\n", what); } } while (0)

static void Pump() { for (int i = 0; i < 5; ++i) { sdlpad::Update(); Sleep(80); } }

int main() {
    setvbuf(stdout, nullptr, _IONBF, 0);
    printf("== init ==\n");
    sdlpad::Update();

    printf("\n== 1. layout coverage for PS2/PS3-style knock-off USB pads (Windows) ==\n");
    struct { unsigned vid, pid; const char* what; } known[] = {
        {0x0e8f, 0x0003, "GreenAsia 'PS3/PC wired gamepad' (very common TEEM-type clone)"},
        {0x0e8f, 0x310d, "GreenAsia PS3 clone (newer)"},
        {0x0810, 0x0001, "'Twin USB Joystick' PS1/PS2 adapter"},
        {0x0810, 0x0003, "'Twin USB' PS2 adapter / PS2-style pad"},
        {0x0079, 0x0006, "DragonRise 'Generic USB Joystick' (most cheap PS2-style pads)"},
        {0x0079, 0x0011, "DragonRise retro pad"},
        {0x2563, 0x0575, "SHANWAN PS3/PC gamepad"},
        {0x2563, 0x0523, "SHANWAN USB gamepad"},
        {0x0583, 0x2060, "iBuffalo / generic"},
        {0x1345, 0x1000, "PS2 USB adapter (Sino Lite)"},
        {0x054c, 0x0268, "Sony DualShock 3 (+ clones that copy its ID)"},
        {0x054c, 0x05c4, "Sony DualShock 4"},
        {0x054c, 0x0ce6, "Sony DualSense"},
        {0x057e, 0x2009, "Nintendo Switch Pro"},
        {0x046d, 0xc216, "Logitech F310 in D (DirectInput) mode"},
        {0x2dc8, 0x6001, "8BitDo SN30 Pro (D-input)"},
    };
    int covered = 0;
    for (auto& k : known) {
        char gs[33];
        snprintf(gs, sizeof gs, "03000000%02x%02x0000%02x%02x000000000000", k.vid & 0xff, k.vid >> 8, k.pid & 0xff, k.pid >> 8);
        SDL_GUID g = SDL_StringToGUID(gs);
        char* m = SDL_GetGamepadMappingForGUID(g);
        const bool ok = m && !strstr(m, "*,");
        if (ok) ++covered;
        printf("%s %04x:%04x %-58s %s\n", ok ? "  ok " : "  -- ", k.vid, k.pid, k.what,
               ok ? (strchr(m, ',') ? strchr(strchr(m, ',') + 1, ',') ? "" : "" : "") : "(no DB layout -> HIDAPI driver or our generic fallback)");
        if (m) { char nm[80]{}; const char* c1 = strchr(m, ','); const char* c2 = c1 ? strchr(c1 + 1, ',') : nullptr;
                 if (c1 && c2) { snprintf(nm, sizeof nm, "%.*s", (int)(c2 - c1 - 1), c1 + 1); printf("       DB name: %s\n", nm); } }
        SDL_free(m);
    }
    printf("  %d of %d have a ready-made layout\n", covered, (int)(sizeof known / sizeof *known));
    CHECK(covered >= 10, "most known knock-off / PlayStation / Switch IDs have a ready-made layout");

    printf("\n== 2. TEEM-like pad with an UNKNOWN layout (12 buttons, 4 axes, 1 hat) ==\n");
    SDL_VirtualJoystickDesc d; SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_UNKNOWN; d.naxes = 4; d.nbuttons = 12; d.nhats = 1;
    d.vendor_id = 0x1234; d.product_id = 0x5678; d.name = "TEEM USB Gamepad (virtual test)";
    SDL_JoystickID vj = SDL_AttachVirtualJoystick(&d);
    CHECK(vj != 0, "virtual TEEM-like pad attached");
    SDL_Joystick* j = SDL_OpenJoystick(vj);
    Pump();
    XINPUT_STATE st{};
    int slot = -1; for (int i = 0; i < sdlpad::kMax; ++i) if (sdlpad::Connected(i)) slot = i;
    CHECK(slot >= 0, "unknown pad became a controller (generic USB layout applied)");
    auto press = [&](int btn, WORD expect, const char* what) {
        SDL_SetJoystickVirtualButton(j, btn, true); Pump();
        sdlpad::GetState(slot, &st);
        char t[128]; snprintf(t, sizeof t, "button %d (%s) -> wButtons 0x%04X (want 0x%04X)", btn + 1, what, st.Gamepad.wButtons, expect);
        CHECK(st.Gamepad.wButtons == expect, t);
        SDL_SetJoystickVirtualButton(j, btn, false); Pump();
    };
    if (slot >= 0) {
        press(2, XINPUT_GAMEPAD_A, "cross");
        press(1, XINPUT_GAMEPAD_B, "circle");
        press(3, XINPUT_GAMEPAD_X, "square");
        press(0, XINPUT_GAMEPAD_Y, "triangle");
        press(4, XINPUT_GAMEPAD_LEFT_SHOULDER, "L1");
        press(5, XINPUT_GAMEPAD_RIGHT_SHOULDER, "R1");
        press(8, XINPUT_GAMEPAD_BACK, "SELECT");
        press(9, XINPUT_GAMEPAD_START, "START");
        press(10, XINPUT_GAMEPAD_LEFT_THUMB, "L3");
        press(11, XINPUT_GAMEPAD_RIGHT_THUMB, "R3");
        SDL_SetJoystickVirtualButton(j, 6, true); SDL_SetJoystickVirtualButton(j, 7, true); Pump(); sdlpad::GetState(slot, &st);
        CHECK(st.Gamepad.bLeftTrigger == 255 && st.Gamepad.bRightTrigger == 255, "L2 / R2 -> full LT / RT");
        SDL_SetJoystickVirtualButton(j, 6, false); SDL_SetJoystickVirtualButton(j, 7, false);
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_UP); Pump(); sdlpad::GetState(slot, &st);
        CHECK(st.Gamepad.wButtons == XINPUT_GAMEPAD_DPAD_UP, "D-pad up -> DPAD_UP");
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_LEFTDOWN); Pump(); sdlpad::GetState(slot, &st);
        CHECK(st.Gamepad.wButtons == (XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_DOWN), "D-pad down-left -> DPAD_DOWN|DPAD_LEFT");
        SDL_SetJoystickVirtualHat(j, 0, SDL_HAT_CENTERED);
        SDL_SetJoystickVirtualAxis(j, 0, 32767); SDL_SetJoystickVirtualAxis(j, 1, -32768);   // left stick right + up
        SDL_SetJoystickVirtualAxis(j, 2, -32768); SDL_SetJoystickVirtualAxis(j, 3, 32767);   // right stick left + down
        Pump(); sdlpad::GetState(slot, &st);
        printf("  sticks: LX %d LY %d RX %d RY %d\n", st.Gamepad.sThumbLX, st.Gamepad.sThumbLY, st.Gamepad.sThumbRX, st.Gamepad.sThumbRY);
        CHECK(st.Gamepad.sThumbLX > 30000 && st.Gamepad.sThumbLY > 30000, "left stick right+up -> +LX +LY (XInput: up = +)");
        CHECK(st.Gamepad.sThumbRX < -30000 && st.Gamepad.sThumbRY < -30000, "right stick left+down -> -RX -RY");
        for (int a = 0; a < 4; ++a) SDL_SetJoystickVirtualAxis(j, a, 0);
        Pump(); sdlpad::GetState(slot, &st);
        CHECK(st.Gamepad.wButtons == 0 && st.Gamepad.sThumbLX == 0 && st.Gamepad.bLeftTrigger == 0, "all released -> neutral");
        sdlpad::Rumble(slot, 40000, 20000); sdlpad::Rumble(slot, 0, 0);
        CHECK(true, "rumble on/off calls don't crash");
    }
    SDL_CloseJoystick(j); SDL_DetachVirtualJoystick(vj); Pump();
    CHECK(slot < 0 || !sdlpad::Connected(slot), "unplugging the pad frees its slot");

    printf("\n== 3. PlayStation-style gamepad (virtual, standard layout) ==\n");
    SDL_VirtualJoystickDesc p; SDL_INIT_INTERFACE(&p);
    p.type = SDL_JOYSTICK_TYPE_GAMEPAD; p.naxes = SDL_GAMEPAD_AXIS_COUNT; p.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    p.button_mask = 0xFFFFFFFFu >> (32 - SDL_GAMEPAD_BUTTON_COUNT); p.axis_mask = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
    p.vendor_id = 0x054c; p.product_id = 0x05c4; p.name = "PS4-style (virtual test)";
    SDL_JoystickID vp = SDL_AttachVirtualJoystick(&p);
    SDL_Joystick* pj = SDL_OpenJoystick(vp);
    Pump();
    int ps = -1; for (int i = 0; i < sdlpad::kMax; ++i) if (sdlpad::Connected(i)) ps = i;
    CHECK(ps >= 0, "PlayStation-style pad connected");
    if (ps >= 0) {
        SDL_SetJoystickVirtualButton(pj, SDL_GAMEPAD_BUTTON_SOUTH, true); Pump(); sdlpad::GetState(ps, &st);
        CHECK(st.Gamepad.wButtons == XINPUT_GAMEPAD_A, "cross -> A"); SDL_SetJoystickVirtualButton(pj, SDL_GAMEPAD_BUTTON_SOUTH, false);
        SDL_SetJoystickVirtualButton(pj, SDL_GAMEPAD_BUTTON_TOUCHPAD, true); Pump(); sdlpad::GetState(ps, &st);
        CHECK(st.Gamepad.wButtons == XINPUT_GAMEPAD_BACK, "touchpad click -> Back"); SDL_SetJoystickVirtualButton(pj, SDL_GAMEPAD_BUTTON_TOUCHPAD, false);
        SDL_SetJoystickVirtualAxis(pj, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767); Pump(); sdlpad::GetState(ps, &st);
        CHECK(st.Gamepad.bRightTrigger == 255, "R2 analog full -> RT 255");
    }
    SDL_CloseJoystick(pj); SDL_DetachVirtualJoystick(vp); Pump();

    printf("\n== RESULT: %d passed, %d failed ==\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}

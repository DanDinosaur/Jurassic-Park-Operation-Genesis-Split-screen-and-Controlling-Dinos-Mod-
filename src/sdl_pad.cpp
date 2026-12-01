// sdl_pad.cpp - JPOG85: non-XInput controllers through SDL3 (see sdl_pad.h).
#include "sdl_pad.h"
#include "log.h"
#include "config.h"
#include <SDL3/SDL.h>
#include <tlhelp32.h>
#include <cstring>
#include <cstdio>
#include <cctype>

namespace {
#include "gcdb_windows.inc"   // const char* const kGcdb[] = { "guid,name,mapping", ... }; (SDL_GameControllerDB, Windows lines)

    struct CS { CRITICAL_SECTION c; CS() { InitializeCriticalSection(&c); } } g_cs;
    struct Lk { Lk() { EnterCriticalSection(&g_cs.c); } ~Lk() { LeaveCriticalSection(&g_cs.c); } };

    struct Pad {
        SDL_JoystickID id = 0;
        SDL_Gamepad*   gp = nullptr;
        XINPUT_STATE   st{};
        DWORD          packet = 0;
        char           name[96]{};
        WORD           rLo = 0, rHi = 0; DWORD rT = 0;   // last rumble sent (re-sent every 150 ms while on)
    } g_pad[sdlpad::kMax];

    int   g_state = 0;            // 0 = not tried, 1 = running, -1 = failed / off
    DWORD g_lastScan = 0;
    SDL_JoystickID g_known[32]{}; int g_nKnown = 0;   // joysticks already looked at (logged / mapping added / skipped)

    bool Known(SDL_JoystickID id) { for (int i = 0; i < g_nKnown; ++i) if (g_known[i] == id) return true; return false; }
    void Remember(SDL_JoystickID id) { if (g_nKnown < 32) g_known[g_nKnown++] = id; }

    void GameDir(char* out, size_t n) {
        GetModuleFileNameA(nullptr, out, (DWORD)n);
        char* sl = strrchr(out, '\\'); if (sl) sl[1] = 0;
    }

    void LoadMappings() {
        int added = 0;
        for (const char* m : kGcdb) if (SDL_AddGamepadMapping(m) >= 0) ++added;
        LOG("pads: generic controllers - %d built-in SDL_GameControllerDB mappings added (plus SDL's own)", added);
        char dir[MAX_PATH]{}, p[MAX_PATH]{};
        GameDir(dir, sizeof(dir));
        // Optional, for players: a newer community gamecontrollerdb.txt and/or their own lines (jpogmod_pads.txt, same format).
        for (const char* f : { "gamecontrollerdb.txt", "jpogmod_pads.txt" }) {
            snprintf(p, sizeof(p), "%s%s", dir, f);
            if (GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES) continue;
            const int n = SDL_AddGamepadMappingsFromFile(p);
            LOG("pads: %s -> %d mappings%s", f, n, n < 0 ? SDL_GetError() : "");
        }
    }

    // A controller SDL has no mapping for (rare cheap pads): give it the most common generic-USB layout
    // (DragonRise / PS2-style: 1=triangle 2=circle 3=cross 4=square, L1 R1 L2 R2 = 5 6 7 8, Select 9, Start 10,
    // stick clicks 11 12, D-pad = hat). Players can override it in jpogmod_pads.txt (the log prints the GUID).
    void AddFallbackMapping(SDL_JoystickID id) {
        SDL_Joystick* j = SDL_OpenJoystick(id);
        if (!j) return;
        const int nb = SDL_GetNumJoystickButtons(j), na = SDL_GetNumJoystickAxes(j), nh = SDL_GetNumJoystickHats(j);
        char guid[64]{}; SDL_GUIDToString(SDL_GetJoystickGUID(j), guid, sizeof(guid));
        const char* nm = SDL_GetJoystickName(j);
        if (nb < 4 || na < 2) {
            LOG("pads: '%s' (GUID %s) %d buttons %d axes %d hats - not a gamepad, ignored", nm ? nm : "?", guid, nb, na, nh);
            SDL_CloseJoystick(j); return;
        }
        char m[512];
        int k = snprintf(m, sizeof(m), "%s,%s,a:b2,b:b1,x:b3,y:b0,leftx:a0,lefty:a1", guid, "Generic USB gamepad");
        auto add = [&](const char* s) { k += snprintf(m + k, sizeof(m) - k, ",%s", s); };
        if (nb > 4)  add("leftshoulder:b4");
        if (nb > 5)  add("rightshoulder:b5");
        if (nb > 6)  add("lefttrigger:b6");
        if (nb > 7)  add("righttrigger:b7");
        if (nb > 8)  add("back:b8");
        if (nb > 9)  add("start:b9");
        if (nb > 10) add("leftstick:b10");
        if (nb > 11) add("rightstick:b11");
        if (na >= 4) add("rightx:a2,righty:a3");
        if (nh > 0)  add("dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2");
        SDL_CloseJoystick(j);
        const int r = SDL_AddGamepadMapping(m);
        LOG("pads: '%s' had no known layout -> generic USB layout %s (%d buttons %d axes %d hats). Mapping: %s",
            nm ? nm : "?", r >= 0 ? "applied" : "FAILED", nb, na, nh, m);
    }

    // Tools that already turn this pad into a virtual Xbox pad (which our XInput code reads). Reading the real pad too would
    // make one controller drive BOTH players, so while one of them runs its kind of pad is left to it.
    const char* RemapperFor(SDL_GamepadType t) {
        const bool ps = t == SDL_GAMEPAD_TYPE_PS3 || t == SDL_GAMEPAD_TYPE_PS4 || t == SDL_GAMEPAD_TYPE_PS5;
        const bool nin = t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO || t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT ||
                         t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT || t == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
        static const struct { const char* exe; int kind; } kTools[] = {   // kind 1 = PlayStation, 2 = Nintendo, 3 = any pad
            {"ds4windows", 1}, {"dsx.exe", 1}, {"dualsensex", 1}, {"ds4tool", 1}, {"scptoolkit", 1}, {"scpservice", 1},
            {"betterjoy", 2}, {"rewasd", 3}};
        static DWORD s_t = 0; static bool s_init = false; static char s_name[4][64];   // [kind] -> running tool, "" = none
        const DWORD now = GetTickCount();
        if (!s_init || now - s_t >= 5000) {          // process list at most every 5 s
            s_init = true; s_t = now; for (auto& n : s_name) n[0] = 0;
            HANDLE sn = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (sn != INVALID_HANDLE_VALUE) {
                PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
                for (BOOL ok = Process32FirstW(sn, &pe); ok; ok = Process32NextW(sn, &pe)) {
                    char n[MAX_PATH]{}; int k = 0;
                    for (const wchar_t* c = pe.szExeFile; *c && k < MAX_PATH - 1; ++c) n[k++] = (char)tolower(*c < 128 ? (int)*c : '?');
                    for (auto& tl : kTools) if (strstr(n, tl.exe)) snprintf(s_name[tl.kind], sizeof(s_name[0]), "%s", n);
                }
                CloseHandle(sn);
            }
        }
        if (s_name[3][0]) return s_name[3];
        if (ps && s_name[1][0]) return s_name[1];
        if (nin && s_name[2][0]) return s_name[2];
        return nullptr;
    }

    bool SkipAsXInput(SDL_JoystickID id) {
        const char* path = SDL_GetJoystickPathForID(id);
        if (path && !strncmp(path, "XInput#", 7)) return true;          // read by our own XInput code (slots 0..3)
        const SDL_GamepadType t = SDL_GetGamepadTypeForID(id);
        return t == SDL_GAMEPAD_TYPE_XBOX360 || t == SDL_GAMEPAD_TYPE_XBOXONE;
    }

    const char* TypeName(SDL_GamepadType t) {
        switch (t) {
        case SDL_GAMEPAD_TYPE_PS3: return "PlayStation 3";
        case SDL_GAMEPAD_TYPE_PS4: return "PlayStation 4";
        case SDL_GAMEPAD_TYPE_PS5: return "PlayStation 5";
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return "Switch Pro";
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return "Joy-Con";
        case SDL_GAMEPAD_TYPE_GAMECUBE: return "GameCube";
        default: return "generic";
        }
    }

    bool Init() {
        if (!config::Get().genericPads) { LOG("pads: [controller] generic_pads = 0 - only Xbox (XInput) controllers"); return false; }
        // XInput pads stay on our own XInput code: SDL only adds what XInput can't see.
        SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");          // raw input would grab Xbox pads too (and needs a message pump)
        SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");               // Windows.Gaming.Input: Xbox pads again
        SDL_SetHint(SDL_HINT_JOYSTICK_GAMEINPUT, "0");
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_XBOX, "0");       // Xbox pads -> XInput, never SDL
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3, "1");        // real DualShock 3 + Sony-ID clones (off by default on Windows)
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        SDL_SetHint(SDL_HINT_JOYSTICK_THREAD, "1");            // SDL's own hotplug thread (we have no message pump here)
        // When the game runs through Steam with Steam Input on, Steam sets SDL_GAMECONTROLLER_IGNORE_DEVICES for the pads it
        // turns into virtual Xbox pads, so they are not read twice.
        if (!SDL_Init(SDL_INIT_GAMEPAD)) { LOG("pads: SDL init FAILED (%s) - only Xbox (XInput) controllers", SDL_GetError()); return false; }
        LoadMappings();
        LOG("pads: generic controllers on (SDL %d.%d.%d: DirectInput + HIDAPI - PlayStation, Switch, 8BitDo, generic USB pads)",
            SDL_MAJOR_VERSION, SDL_MINOR_VERSION, SDL_MICRO_VERSION);
        return true;
    }

    void ToXInput(Pad& p) {
        SDL_Gamepad* g = p.gp;
        WORD b = 0;
        auto bt = [&](SDL_GamepadButton s, WORD x) { if (SDL_GetGamepadButton(g, s)) b |= x; };
        bt(SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A);          // cross / B on Switch (by position, like an Xbox pad)
        bt(SDL_GAMEPAD_BUTTON_EAST,  XINPUT_GAMEPAD_B);
        bt(SDL_GAMEPAD_BUTTON_WEST,  XINPUT_GAMEPAD_X);
        bt(SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y);
        bt(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  XINPUT_GAMEPAD_LEFT_SHOULDER);
        bt(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER);
        bt(SDL_GAMEPAD_BUTTON_BACK,  XINPUT_GAMEPAD_BACK);       // Select / Share / Create / Minus
        bt(SDL_GAMEPAD_BUTTON_TOUCHPAD, XINPUT_GAMEPAD_BACK);    // PS4/PS5 touchpad click also = Back
        bt(SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START);
        bt(SDL_GAMEPAD_BUTTON_LEFT_STICK,  XINPUT_GAMEPAD_LEFT_THUMB);
        bt(SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB);
        bt(SDL_GAMEPAD_BUTTON_DPAD_UP,    XINPUT_GAMEPAD_DPAD_UP);
        bt(SDL_GAMEPAD_BUTTON_DPAD_DOWN,  XINPUT_GAMEPAD_DPAD_DOWN);
        bt(SDL_GAMEPAD_BUTTON_DPAD_LEFT,  XINPUT_GAMEPAD_DPAD_LEFT);
        bt(SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT);
        auto ax = [&](SDL_GamepadAxis a) { return (int)SDL_GetGamepadAxis(g, a); };
        auto flip = [](int v) { v = -v - 1; return (SHORT)(v < -32768 ? -32768 : v > 32767 ? 32767 : v); };   // SDL: down = +, XInput: up = +
        auto trig = [](int v) { v = v <= 0 ? 0 : (v * 255 + 16383) / 32767; return (BYTE)(v > 255 ? 255 : v); };
        XINPUT_GAMEPAD& x = p.st.Gamepad;
        const WORD oldB = x.wButtons; const SHORT o1 = x.sThumbLX, o2 = x.sThumbLY, o3 = x.sThumbRX, o4 = x.sThumbRY;
        const BYTE o5 = x.bLeftTrigger, o6 = x.bRightTrigger;
        x.wButtons = b;
        x.sThumbLX = (SHORT)ax(SDL_GAMEPAD_AXIS_LEFTX);  x.sThumbLY = flip(ax(SDL_GAMEPAD_AXIS_LEFTY));
        x.sThumbRX = (SHORT)ax(SDL_GAMEPAD_AXIS_RIGHTX); x.sThumbRY = flip(ax(SDL_GAMEPAD_AXIS_RIGHTY));
        x.bLeftTrigger  = trig(ax(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
        x.bRightTrigger = trig(ax(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
        if (b != oldB || x.sThumbLX != o1 || x.sThumbLY != o2 || x.sThumbRX != o3 || x.sThumbRY != o4 || x.bLeftTrigger != o5 || x.bRightTrigger != o6)
            p.st.dwPacketNumber = ++p.packet;
    }

    void Scan() {
        int n = 0;
        SDL_JoystickID* js = SDL_GetJoysticks(&n);
        // closed / unplugged
        for (Pad& p : g_pad) if (p.gp && !SDL_GamepadConnected(p.gp)) {
            LOG("pads: generic controller '%s' disconnected", p.name);
            SDL_CloseGamepad(p.gp); p = Pad{};
        }
        for (int i = 0; js && i < n; ++i) {
            const SDL_JoystickID id = js[i];
            bool open = false; for (Pad& p : g_pad) if (p.gp && p.id == id) open = true;
            if (open) continue;
            const bool first = !Known(id);
            if (first) Remember(id);
            if (SkipAsXInput(id)) continue;
            if (!SDL_IsGamepad(id)) { if (first) AddFallbackMapping(id); if (!SDL_IsGamepad(id)) continue; }
            if (const char* tool = RemapperFor(SDL_GetGamepadTypeForID(id))) {
                if (first) LOG("pads: '%s' is left to %s (it already turns it into an Xbox pad - reading it twice would move both players)",
                               SDL_GetGamepadNameForID(id) ? SDL_GetGamepadNameForID(id) : "?", tool);
                continue;
            }
            Pad* slot = nullptr; for (Pad& p : g_pad) if (!p.gp) { slot = &p; break; }
            if (!slot) { if (first) LOG("pads: more than %d generic controllers - extra one ignored", sdlpad::kMax); continue; }
            SDL_Gamepad* g = SDL_OpenGamepad(id);
            if (!g) { if (first) LOG("pads: could not open controller %u (%s)", (unsigned)id, SDL_GetError()); continue; }
            *slot = Pad{}; slot->id = id; slot->gp = g;
            const char* nm = SDL_GetGamepadName(g);
            snprintf(slot->name, sizeof(slot->name), "%s", nm ? nm : "controller");
            char guid[64]{}; SDL_GUIDToString(SDL_GetGamepadGUIDForID(id), guid, sizeof(guid));
            LOG("pads: generic controller connected -> slot %d: '%s' (%s, VID %04X PID %04X, GUID %s, rumble %s)",
                sdlpad::kFirstSlot + (int)(slot - g_pad), slot->name, TypeName(SDL_GetGamepadType(g)),
                SDL_GetGamepadVendor(g), SDL_GetGamepadProduct(g), guid,
                SDL_GetBooleanProperty(SDL_GetGamepadProperties(g), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false) ? "yes" : "no");
        }
        SDL_free(js);
    }
}

namespace sdlpad {
void Update() {
    Lk l;
    if (g_state == 0) g_state = Init() ? 1 : -1;
    if (g_state != 1) return;
    SDL_UpdateGamepads();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);      // nobody reads SDL's event queue - keep it empty
    const DWORD now = GetTickCount();
    if (now - g_lastScan >= 250) { g_lastScan = now; Scan(); }
    for (Pad& p : g_pad) if (p.gp) {
        ToXInput(p);
        if ((p.rLo || p.rHi) && now - p.rT >= 150) { SDL_RumbleGamepad(p.gp, p.rLo, p.rHi, 300); p.rT = now; }
    }
}
bool Connected(int i) { Lk l; return i >= 0 && i < kMax && g_pad[i].gp; }
bool GetState(int i, XINPUT_STATE* st) {
    Lk l;
    if (i < 0 || i >= kMax || !g_pad[i].gp) return false;
    if (st) *st = g_pad[i].st;
    return true;
}
void Rumble(int i, WORD low, WORD high) {
    Lk l;
    if (i < 0 || i >= kMax || !g_pad[i].gp) return;
    Pad& p = g_pad[i];
    if (low == p.rLo && high == p.rHi) return;
    p.rLo = low; p.rHi = high; p.rT = GetTickCount();
    SDL_RumbleGamepad(p.gp, low, high, (low || high) ? 300 : 0);
}
const char* Name(int i) { return (i >= 0 && i < kMax && g_pad[i].gp) ? g_pad[i].name : ""; }
}

// sdl_pad.h - JPOG85: every controller that is NOT an XInput (Xbox-style) pad, read through SDL3 (statically linked):
// PlayStation 3/4/5, Switch Pro / Joy-Con / Switch 2, 8BitDo, Stadia, Steam, generic USB / PS2-style DirectInput pads
// (TEEM, DragonRise, "Twin USB" PS2 adapters, Logitech D-mode ...). Each one shows up as an extra "XInput slot" 4..7
// in padslots, so every other part of the mod sees it exactly like an Xbox pad (A = bottom face button, etc.).
// Xbox / XInput pads (ROG Ally built-in, Xbox Series pads, Steam Input's virtual pads) stay on plain XInput (slots 0..3).
#pragma once
#include <windows.h>
#include <xinput.h>

namespace sdlpad {
    constexpr int kFirstSlot = 4;     // padslots slot of generic pad 0
    constexpr int kMax       = 4;     // generic pads 0..3 -> slots 4..7

    void Update();                                    // init on first call, hotplug, refresh states (call from the pad thread)
    bool Connected(int i);                            // i = 0..kMax-1
    bool GetState(int i, XINPUT_STATE* st);           // false = not connected
    void Rumble(int i, WORD low, WORD high);          // XInput motor speeds
    const char* Name(int i);
}

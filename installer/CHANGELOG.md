# Changelog

## v6 (JPOG85) — 2026-12-01
- **Almost every controller works, no Steam needed:** PlayStation 3 / 4 / 5, Switch Pro / Joy-Con, 8BitDo, Logitech (D mode) and generic USB / PS2-style / PS3 knock-off pads (TEEM, Twin USB, DragonRise, SHANWAN, GreenAsia ...), read through SDL3 (built into `dinput8.dll`) with the SDL_GameControllerDB layouts; Xbox pads stay on XInput exactly as before. Unknown pads get the common generic-USB layout and are named in `jpogmod.log`; own layouts go in `jpogmod_pads.txt`.
- Players still follow whichever controllers are connected (now any kind, up to 4 extra pads); rumble on non-Xbox pads that have it; PS touchpad click = Back.
- Steam Input / DS4Windows / DualSenseX / BetterJoy / reWASD: their virtual Xbox pads are used and the real pad is not read twice.
- New setting `[controller] generic_pads` (1 = on, 0 = Xbox controllers only).

## v5 (JPOG84) — 2026-11-28
- **F8 toggles split-screen ↔ normal full screen:** Press **F8** while the game is focused to switch cleanly from split-screen to the normal vanilla full-screen view (full viewport, full-screen HUD scaling/pinning, and player 2 controls cleanly stopped). Press **F8** again to return to split-screen automatically.
- **Controller ↔ keyboard + mouse key moved to F7 / Shift+F7:** To avoid conflicting with the new F8 split-screen toggle, `[pc2] toggle_key` now defaults to **F7** (and legacy `toggle_key = F8` in existing `jpogmod.ini` files is remapped automatically to F7). Player 2 keyboard + mouse join is now **Shift+F7**.
- **Improved dinosaur roar/calls (JPOG83–JPOG83c):** Tap **Y** repeatedly to restart calls immediately; supports optional per-species call audio in `jpogmod\calls\<Species>.wav` and `<Species>_hold.wav`, with fixed roar/eat/sleep branching.

## v4 (JPOG82) — 2026-11-19
- **Knock-over & finishing moves:** Press **LT + RT together** while riding to knock a smaller rival dinosaur over; at ≤ 5 % health, **LT + RT** triggers the finishing move (species paired kill where available, otherwise a final lunge/strike). **LB / RB** now only turn the dinosaur.
- **Damage messages:** On-screen damage dealt/taken messages in your half, naming all 25 species, plus a finishing-move-ready prompt.
- **Bending trees:** Dinosaurs push trees aside and they spring back instead of spinning wildly at high frame rates.
- **One window at a time in split-screen:** While one player has a window open, the other waits with a hint (both controller and keyboard + mouse); question popups (vaccinate, sell, etc.) keep the asking player's window open and let that player answer.
- **Fixes:** LB / RB turn the dinosaur body as well as the camera; RB + D-pad Up takes the aimed dinosaur; resting dinosaurs lie down/sleep properly; hatchery and dual-window crash fixes.

## v3 (JPOG79) — 2026-11-10
- **Player 2 on keyboard + mouse:** Second physical keyboard + mouse with own pointer and round toolbar (Build / Manager / Dinosaurs / Actions / Options + mail).
- **Easier dinosaur steering:** Heading-locked walk with camera or LB/RB turning, full left/right side-step, sleep on right-stick click.
- **Helicopter & building modes for either player:** Whoever triggers helicopter flight or building modes (safari/balloon track, ride photos, turret, security camera) receives the HUD/control.
- **Input-aware hints, eating visitors, building destruction, P2 repair, and crash guards** (twister/particles, FMOD stream race, state guard).

## v2 (JPOG69) — 2026-11-09
- Built-in Hor+ widescreen with unstretched edge-pinned HUD, borderless window, Alt+F4, mouse speed, and smooth camera.
- Full Xbox controller play, 2-player split-screen co-op with independent P2 menus/tools/windows, and dinosaur riding/fighting.

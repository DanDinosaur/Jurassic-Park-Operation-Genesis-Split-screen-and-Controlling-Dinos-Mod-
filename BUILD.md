# Building dinput8.dll

Cross-compiled with **llvm-mingw** (tested: release 20251104, `ucrt-ubuntu-22.04-x86_64`) from
https://github.com/mstorsjo/llvm-mingw/releases (Linux or WSL; Windows llvm-mingw builds work the same way).

## 1. SDL3 (static, 32-bit) - non-Xbox controllers (v6+)

SDL 3.4.0 source from https://github.com/libsdl-org/SDL/releases. SDL only lets DirectInput joysticks build when audio or
video is on, so first change the `SDL_DIRECTX` line in `CMakeLists.txt`:

```
sed -i 's/dep_option(SDL_DIRECTX \(.*\) "SDL_AUDIO OR SDL_VIDEO;WINDOWS" OFF)/dep_option(SDL_DIRECTX \1 "WINDOWS" OFF)/' SDL3-3.4.0/CMakeLists.txt
mkdir sdlb && cd sdlb
cmake ../SDL3-3.4.0 -G Ninja -DCMAKE_SYSTEM_NAME=Windows \
  -DCMAKE_C_COMPILER=i686-w64-mingw32-clang -DCMAKE_CXX_COMPILER=i686-w64-mingw32-clang++ \
  -DCMAKE_RC_COMPILER=i686-w64-mingw32-windres -DCMAKE_BUILD_TYPE=Release \
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF -DSDL_AUDIO=OFF -DSDL_VIDEO=OFF -DSDL_RENDER=OFF \
  -DSDL_GPU=OFF -DSDL_CAMERA=OFF -DSDL_DIALOG=OFF -DSDL_TRAY=OFF -DSDL_POWER=OFF -DSDL_DIRECTX=ON \
  -DCMAKE_INSTALL_PREFIX=$PWD/../sdl3
ninja && ninja install
```

The configure summary must say `Joystick drivers: dinput hidapi rawinput virtual wgi xinput`.

## 2. The mod

```
i686-w64-mingw32-clang++ -O2 -std=c++17 -Wall -Wno-unknown-pragmas \
  -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_CRT_SECURE_NO_WARNINGS -DMINGW_HAS_SECURE_API -Isdl3/include \
  -static -static-libgcc -static-libstdc++ -shared -Wl,--kill-at -s -o dinput8.dll \
  src/*.cpp sdl3/lib/libSDL3.a \
  -lxinput9_1_0 -luser32 -lshlwapi -lkernel32 -lsetupapi -lole32 -loleaut32 -limm32 -lversion -lwinmm \
  -lgdi32 -luuid -lcfgmgr32 -ladvapi32 -lshell32
```

Do **not** add `-ldinput8`: the DLL *is* dinput8.dll. SDL opens the real DirectInput through COM.

Check the result:

```
llvm-readobj --coff-exports dinput8.dll   # DirectInput8Create, DllCanUnloadNow, DllGetClassObject,
                                          # DllRegisterServer, DllUnregisterServer, GetdfDIJoystick, JPOGMod_GetHudRect
llvm-readobj --coff-imports dinput8.dll | grep -i "xinput\|dinput"   # xinput9_1_0.dll only, no dinput8
```

## 3. Controller test (no game needed)

`test/test_pads.cpp` checks the controller layer (`src/sdl_pad.cpp`): ready-made layouts for common PS2/PS3-style
knock-offs, PlayStation, Switch and 8BitDo IDs, and simulated pads (an unknown 12-button PS2-style pad and a PlayStation-style
pad) pressed button by button and turned into the Xbox-style state the mod reads. It builds for Windows the same way as the
mod (`src/sdl_pad.cpp` + `libSDL3.a`), or natively on Linux with the small Windows stand-ins in `test/shim`:

```
g++ -std=c++17 -Itest/shim -I<linux SDL3>/include -o test_pads test/test_pads.cpp src/sdl_pad.cpp <linux SDL3>/lib/libSDL3.a -lpthread -ldl -lm
./test_pads
```

Last result: `test/test_result_native.txt`.

Notes
- 32-bit (i686) only - the game is 32-bit.
- `-lxinput9_1_0`, not `-lxinput` (XINPUT1_3.dll is not on every Windows).
- `proxy.cpp` loads the real system dinput8.dll at run time and forwards to it; `dinput8.def` is `LIBRARY dinput8` only.
- `src/gcdb_windows.inc` = the Windows lines of SDL_GameControllerDB (zlib licence), regenerate from its `gamecontrollerdb.txt`.
- Engine addresses in the source are for the retail PC `SimJP.exe` (5,775,360 bytes).
- Put the built `dinput8.dll` in `installer/files/` and run `installer/install.bat`.

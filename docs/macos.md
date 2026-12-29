# macOS build (native, SDL2)

The engine builds natively on Apple Silicon with clang and SDL2, without Wine. Rules, missions, pictures and the autopilot can be worked on there without Windows. Windows (XP and later) stays the platform the game is made for.

## Build, test, run

```
brew install cmake sdl2
sh tools/build-mac.sh                  # into .local/bin-mac
sh tools/build-mac.sh -t               # and runs all tests, several at a time
sh tools/build-mac.sh -t autopilot     # only the cases with this in their name
.local/bin-mac/roborumble -data ~/Games/roborumble
.local/bin-mac/re-roborumble-launcher -data ~/Games/roborumble   # the launcher, window by SDL
```

The first configuration loads anvil (shared code, fixed tag in `CMakeLists.txt`) from GitHub. `ANVIL_DIR=<path>` takes a local checkout.

**Game data:** the folder that holds `PAK` and `PAK2`, looked for in `ROBORUMBLE_GAME_DIR`, then `.local/game` of the main work tree, then `~/Games/roborumble`. Without it the cases that need it are skipped.

**Pictures:** the tests write them next to the test program (`.local/bin-mac/mission-shots`, `menu-shots`, `end-shots`, `autopilot-shots` and others), as on Windows.

## Hidden runs

In background mode (`ROBORUMBLE_BACKGROUND=1`, `-background`, `-shot`, `-quit`, every test) there is no window: SDL is not started, so nothing shows, takes the focus or makes a sound. The software renderer still draws every picture. A test clicks through a file that `ROBORUMBLE_INPUT` names (`wait 1500`, `click 320 188`), because there is no window to send messages to. A game started that way ends with the program that started it.

## One implementation per platform

CMake picks the file, the rest of the code knows only the header.

| Part | Windows | macOS |
| --- | --- | --- |
| Window, mouse, keyboard (`platform/window.h`) | `window.cpp` (Win32, GDI) | `window_sdl.cpp` on `re::sdl::Window` of anvil |
| Sound (`platform/sound.h`) | `sound_win32.cpp` (waveOut) | `sound_sdl.cpp` on `re::sdl::AudioOutput`; both only play what `mixer.cpp` mixes |
| Files and folders (`platform/files.h`) | `files_win32.cpp` | `files_posix.cpp` |
| Graphics card (`gfx/renderer.h`) | `d3d9_renderer.cpp` | none (`d3d9_none.cpp`): software |
| Tests (`tests/support.h`) | `platform_win32.cpp` | `platform_posix.cpp` |

## What only Windows checks

- Direct3D 9 against the software renderer. `gfx_renderers_match` exists only there, like `app_internal_menu_teleports`, which sends window messages. The cases that run a mission in both renderers use a second software renderer on macOS: their pictures and rules count, their comparison says nothing.
- That comparison is exact only on a graphics card: the CI runners draw with WARP, where up to 2 % of the pixels may differ.
- The leak check, the 32 bit build with v141_xp and the oracle (`tools/oracle`, runs the original).
- The recorded progress (`tools/progress.py --record` reads `.local/bin`, which only `tools/build.py` on Windows fills).

A change to `engine/gfx/d3d9_renderer.cpp`, `renderer.h` or the shaders therefore still needs Windows with game data. The CI on GitHub builds and tests both systems without game data.

## What differs

- Sizes are real pixels: on a Retina display the window is half as large in points, and the game scales by whole numbers.
- Option+Enter or Cmd+Enter switches between window and borderless full screen.
- `roborumble.ini`, the log and the saved games lie next to the program, as on Windows.
- clang runs with `-ffp-contract=off`. Without it, it fuses multiplications and additions and rounds differently from MSVC.
- There is no app bundle and no signature.

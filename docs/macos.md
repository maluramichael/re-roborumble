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

In background mode (`ROBORUMBLE_BACKGROUND=1`, `-background`, `-shot`, `-quit`, every test) there is no window: nothing shows, takes the focus or makes a sound. The software renderer runs without SDL, OpenGL gets a hidden window for its context and draws into a frame of its own. A test clicks through a file that `ROBORUMBLE_INPUT` names (`wait 1500`, `click 320 188`), because there is no window to send messages to. A game started that way ends with the program that started it.

## One implementation per platform

CMake picks the file, the rest of the code knows only the header.

| Part | Windows | macOS |
| --- | --- | --- |
| Window, mouse, keyboard (`platform/window.h`) | `window.cpp` (Win32, GDI) | `window_sdl.cpp` on `re::sdl::Window` of anvil |
| Sound (`platform/sound.h`) | `sound_win32.cpp` (waveOut) | `sound_sdl.cpp` on `re::sdl::AudioOutput`; both only play what `mixer.cpp` mixes |
| Files and folders (`platform/files.h`) | `files_win32.cpp` | `files_posix.cpp` |
| Graphics card (`make_card_renderer()` in `gfx/renderer.h`) | `d3d9_renderer.cpp` | `gl_renderer.cpp`: OpenGL 3.3 on `re/gl` of anvil |
| Tests (`tests/support.h`) | `platform_win32.cpp` | `platform_posix.cpp` |

## What only Windows checks

- Direct3D 9 against the software renderer. On macOS and Linux the same cases (`gfx_renderers_match`, `preview_renders_every_map`, the missions in both renderers) compare OpenGL with it.
- That comparison is exact only on a graphics card: the CI runners draw with WARP on Windows and llvmpipe on Linux, where up to 2 % of the pixels may differ.
- The leak check, the 32 bit build with v141_xp and the oracle (`tools/oracle`, runs the original).
- The recorded progress (`tools/progress.py --record` reads `.local/bin`, which only `tools/build.py` on Windows fills).

A change to `engine/gfx/d3d9_renderer.cpp`, `glow_runs.h`, `renderer.h` or the `.hlsl` shaders therefore still needs Windows with game data. The CI on GitHub builds and tests both systems without game data.

## Renderer

`renderer = auto` takes OpenGL and falls back to software, also where OpenGL has no graphics card and draws on the processor (llvmpipe: 45 ms for a picture at 1920x1080 that the software renderer draws in 3 ms), `opengl` insists on it, `gdi` is software. Without OpenGL 3.3 the reason stands in `roborumble.log`. On Linux the tests compare software with software when there is no OpenGL; `ROBORUMBLE_TEST_GL=1` makes that a failure. How fast it is: [architecture.md](architecture.md#where-the-time-of-a-picture-goes).

## What differs

- Sizes are real pixels: on a Retina display the window is half as large in points, and the game scales by whole numbers.
- Option+Enter or Cmd+Enter switches between window and borderless full screen.
- `roborumble.ini`, the log and the saved games lie next to the program, as on Windows.
- clang runs with `-ffp-contract=off`. Without it, it fuses multiplications and additions and rounds differently from MSVC.
- There is no app bundle and no signature.

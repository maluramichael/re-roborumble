# Building

How to build re-roborumble, an unofficial fan-made engine for Robo Rumble, from source.

## Windows

You need Visual Studio 2022 with the components "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later, and [uv](https://docs.astral.sh/uv/) for the Python tools.

```
uv run --no-project python -I tools/build.py     # build into .local/bin and run the tests
uv run --no-project python -I tools/check.py     # format, lint, tests with AddressSanitizer
uv run --no-project python -I tools/run_tests.py shop    # the tests again without a build, here those with "shop"
```

`tools/run_tests.py` starts the test program once per case and up to eight cases at once (no more than the cores), the
longest first by the times of the last run; `tools/build.py` runs the tests that way too. Each case runs in a folder
`.local/bin/run/<slot>/`, and what it writes there (`end-shots`, `mission-shots` and the other pictures) moves to
`.local/bin/` when it ends, as after a run in one process.
`--one-process` (both scripts) runs the cases one after the other in one process, in about 17 minutes with game data.
Only that finds a case that fails after another one, on a cache or a global the earlier one left behind: run it before a
pull request that touches such state. The CI has no game data and checks only the cases without it in one process.

## macOS

On Apple Silicon the engine builds natively with clang and SDL2 and draws with OpenGL: `sh tools/build-mac.sh -t`, see [macos.md](macos.md).

## Linux

The game and its launcher build natively with gcc or clang and SDL2, draw with OpenGL 3.3 (or in software without it) and use the same POSIX and SDL2 parts as on macOS ([macos.md](macos.md)). Releases carry `re-roborumble-linux-x86_64.tar.gz` for players: unpack it, start `./re-roborumble-launcher` and choose the folder of the game; on a Steam Deck in Desktop Mode, without Proton. SDL2 is built into the programs, and `README.txt` in the archive says what the system needs. `tools/linux_package.py build` makes the archive in a container with an old glibc (needs Docker), `try` starts it on another distribution; the job `linux` of `.github/workflows/build.yml` runs both.

To build from source on Ubuntu 24.04:

```
sudo apt-get install -y build-essential cmake git python3 libsdl2-dev libgl1-mesa-dev libfreetype-dev libfontconfig1-dev libpng-dev
cmake -S . -B .local/build-linux -DCMAKE_BUILD_TYPE=Release "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$PWD/.local/bin-linux"
cmake --build .local/build-linux --parallel
```

Keep the output directory: the launcher starts the game beside itself, and the tests start the launcher beside them. To play, copy both into your Robo Rumble folder and start the launcher:

```
cp .local/bin-linux/roborumble .local/bin-linux/re-roborumble-launcher <game folder>/
<game folder>/re-roborumble-launcher
```

The launcher takes the game data beside itself, keeps the settings in `roborumble.ini` there and starts `roborumble`. Browse opens the folder dialog of `zenity` or `kdialog`; without either, type the folder.

Tried on Arch Linux (x86_64, gcc 16, clang 23, SDL 2 through sdl2-compat): build, the launcher tests with game data, the launcher finding the data beside it and starting the game with the chosen settings, all unattended without a visible window. Not tried: playing on a real desktop, Wayland or X11, sound output, the folder dialog. The CI builds with gcc and clang on Ubuntu 24.04.

## Tests

Tests that need game data look for it in `.local/game` and are skipped without it. One of them plays the first mission with mouse and keyboard events only, from the start of the program to the debriefing, and wins it. How the code is laid out: [architecture.md](architecture.md).

Game and test runs of scripts and agents use the background mode (`ROBORUMBLE_BACKGROUND=1`): the window is off screen and there are no dialogs.

### Broken files and the sanitizers

`tests/test_broken_files.cpp` damages files at random places, always the same ones: the game's own when they are there, made-up ones otherwise. A reader may accept them or throw a `std::runtime_error`, nothing else. A new reader gets its line there. `ROBORUMBLE_TEST_BROKEN_ROUNDS=20` changes every file 20 times as often.

The job `sanitizers` in `.github/workflows/platforms.yml` runs the tests without game data on Linux under clang's address, leak and undefined behaviour checks. The same with game data, on Linux or in WSL:

```
F="-fsanitize=address,undefined,float-divide-by-zero -fno-sanitize-recover=all -fno-omit-frame-pointer -g1 -O1"
cmake -S . -B .local/build-sanitizers -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ "-DCMAKE_C_FLAGS=$F" "-DCMAKE_CXX_FLAGS=$F" "-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=$PWD/.local/bin-sanitizers"
cmake --build .local/build-sanitizers --parallel
ROBORUMBLE_BACKGROUND=1 SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy .local/bin-sanitizers/roborumble_test <game folder> broken
```

## Screenshots of the README

```
uv run --no-project --with pillow python -I tools/shots.py     # needs game data and tools/build.py before
```

The pictures are listed in `docs/images/shots.txt`, their scenes are in `tests/test_gallery.cpp`.

## Looking into the game data

The German CD release and the German GOG version 1.08 were compared and hold the same data apart from one setting.

```
uv run --no-project python -I tools/pak.py extract "<game folder>/DATA/DATA/PAK" .local/pak
uv run --no-project python -I tools/formats.py .local/pak
uv run --no-project python -I tools/render_map.py .local/pak a-01 .local/a-01.png
```

The extracted files stay on your machine; do not commit them.

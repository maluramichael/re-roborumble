# Building

## Windows

You need Visual Studio 2022 with the components "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later, and [uv](https://docs.astral.sh/uv/) for the Python tools.

```
pwsh -File tools/build.ps1          # build into .local/bin and run the tests
pwsh -File tools/check.ps1          # format, lint, tests with AddressSanitizer
```

## macOS

On Apple Silicon the engine builds natively with clang and SDL2 and draws in software: `sh tools/build-mac.sh -t`, see [macos.md](macos.md).

## Tests

Tests that need game data look for it in `.local/game` and are skipped without it. One of them plays the first mission with mouse and keyboard events only, from the start of the program to the debriefing, and wins it. How the code is laid out: [architecture.md](architecture.md).

Game and test runs of scripts and agents use the background mode (`ROBORUMBLE_BACKGROUND=1`): the window is off screen and there are no dialogs.

## Screenshots of the README

```
uv run --no-project --with pillow python -I tools/shots.py     # needs game data and tools/build.ps1 before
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

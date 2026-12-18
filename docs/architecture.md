# Architecture

An own engine for Robo Rumble in C++17 for Windows XP and later. It reads the data files of the player's copy (the PAK archives and the formats inside them). It contains no code from the original programs, hooks nothing and loads no original DLL. Today it opens a window and shows one texture of the game; the game itself is still to be written.

## Layers

Dependencies point downwards only.

```
app        command line, wiring, main loop
  gfx      one renderer interface, Direct3D 9 and software/GDI behind it, PNG output
  assets   PAK archives and the original file formats
  platform window, messages, background mode
    anvil  shared code of the re-* projects (log, background mode, memory limit, test frame)
```

| Folder | Responsibility | Depends on |
|---|---|---|
| `engine/assets` | `pak.cpp`: the archives and where they are; `texture.cpp`: `.3df` to pixels | |
| `engine/gfx` | `renderer.h` and the two backends, `image.h`, `png.cpp` | |
| `engine/platform` | Win32 window | anvil |
| `app` | switches (`options.cpp`), main loop (`main.cpp`) | everything above |
| `tests` | one program; cases with game data are skipped without it | everything |

`tools/oracle` is not part of the engine: it runs the original with a stand-in `DDRAW.dll` that records its pictures (`docs/oracle.md`, German). Only there is anything hooked.

`game` (rules, missions, menus) comes with the first mission as a layer between `app` and the rest. It will know nothing about windows or the graphics API.

## Data flow

1. `find_pak_folder` looks for the archives below the game folder (installed, GOG or CD layout).
2. `PakSet` indexes all archives once and reads entries on demand.
3. `decode_3df` turns a texture into an `Image` (0xAARRGGBB).
4. `Renderer` draws triangles of screen coordinates with a texture and presents the frame.

The contract between the program and a renderer is `engine/gfx/renderer.h`. Both backends must produce the same pixels: pixel centres at x + 0.5, top-left fill rule, vertices snapped to 1/16 pixel, point sampling, wrapping texture coordinates. `gfx_renderers_match` compares them.

## Rules

- XP: toolset `v141_xp`, 32 bit, static runtime. Direct3D 9 is loaded at run time, nothing newer than XP is linked.
- Only `platform`, the renderer backends and `app` include `windows.h`; `assets` uses it for wide file names.
- Only `assets` knows where bytes come from.
- Tests and agent runs use the background mode (`ROBORUMBLE_BACKGROUND=1` or `-background`): the window is off screen and never activated, there are no dialogs.
- Errors go to `roborumble.log` next to the program.

## Where things are

| I want to | Look at |
|---|---|
| add a command line switch | `app/options.cpp`, `tests/test_app.cpp` |
| read another file format | `engine/assets/`, a case in `tests/` that reads every such file |
| draw something new | `engine/gfx/renderer.h`, both backends |
| add a test | `tests/test_<module>.cpp`, `RE_TEST(name)` or `RE_TEST_DATA(name)` |
| list a feature as done | `progress/features.txt` |

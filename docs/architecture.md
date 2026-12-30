# Architecture

All documents are listed in the [index](README.md).

An own engine for Robo Rumble in C++17 for Windows XP and later. It reads the data files of the player's copy (the PAK archives and the formats inside them). It contains no code from the original programs, hooks nothing and loads no original DLL. The Red Star campaign plays from the logos to the credits; the missions of Terraflux have no rules yet.

## Layers

Dependencies point downwards only.

```
app        command line, wiring, main loop, sound
  game     talks, the main menu and the 3D view; no window, no graphics API of its own
  gfx      one renderer interface, Direct3D 9 and software/GDI behind it, PNG output
  assets   PAK archives and the original file formats
  platform window, messages, background mode
    anvil  shared code of the re-* projects (log, background mode, memory limit, test frame)
```

| Folder | Responsibility | Depends on |
|---|---|---|
| `engine/game` | `films.cpp`: the logos and the intro before the menu, with their subtitles; `dialog.cpp`: the `*.dlg` scripts; `menu_options.cpp`: its options pages; `mission_keys.cpp`: the keys of a mission, help, pause and the camera jumps; `modern_controls.cpp`: the optional modern mouse and keys with the attack-move; `robot_shadows.cpp`: the optional shadows below the robots; `screenshot.cpp`: the D key's picture; `menu.cpp`: intro, choice of the side and the briefing room with the main menu, the professor's shop, the debriefing and the saved games, composed at 640x480; `bandit.cpp`: the slot machine that haggles over a price; `game.cpp`: menu, mission and the doors between them, fed with the events of a player; `layout.h`: where the 640x480 pictures and the mission view stand in a window of another size; `backdrop.cpp`: the blurred borders beside the 640x480 pictures; `report.cpp`: what a won mission reports and pays; `save.cpp`: saved campaigns; `internal_menu.cpp`: the menu behind F10 with the settings and the teleporter for testers; `mission_sounds.cpp` and `speakers.cpp`: what is heard of a mission and where, `hearing.cpp`: how loud and from which side that is at the camera, `soundscape.cpp`: all sounds, the films and the music on their way into the mixer; `preview.cpp`: the camera files and the 3D view of a map (ground and obstacles) in the briefing; `light.cpp`: light and shadows as the original computes them; `mission.cpp`: the 3D view of a running mission (camera, bases, robots from the models of `robots/`); `world.cpp`: the rules of a mission without graphics (parts, funds, production, walking); `hazards.cpp`: water and acid, the fans, the Magneton and the Buzzer, and what the code of missions 5 and 6 sets up; `grid.cpp`: the cells of a map and what blocks them; `path.cpp`: the path finder | assets, gfx |
| `engine/assets` | `pak.cpp`: the archives and where they are; `texture.cpp`: `.3df`, `picture.cpp`: `.tga` and `.pcx`, `font.cpp`: `.fnt`, `map.cpp`: the files of a map and `obstcls.dat`, `mesh.cpp`: `.msh` and `.msa`, `avi.cpp`: the films' container, `indeo5.cpp`: their pictures | |
| `engine/gfx` | `renderer.h` and the two backends, which draw the performance display over the shown picture only (`d3d9_overlay.cpp`), `image.h`, `png.cpp` | |
| `engine/platform` | `mixer.cpp`: everything that sounds in one stream, `music.cpp`: the Ogg Vorbis files; window, sound device, files: one implementation for Windows, one for macOS (`docs/macos.md`) | anvil |
| `app` | switches and `roborumble.ini` (`options.cpp`), main loop (`main.cpp`), the performance display of anvil and `Ctrl+F11` (`performance.cpp`), the autopilot of the campaign (`pilot/`, events of a player only; the tests drive the same one) and the recording of its run (`showcase.cpp`) | everything above |
| `launcher` | `re-roborumble-launcher`: the launcher of anvil (`anvil::launcher`, `anvil::launcher_ui`) with the settings, switches, game folder check and box of this game; title picture, lettering, spine and icon in `art/` | app (`options.cpp`), assets, anvil |
| `tests` | one program; cases with game data are skipped without it | everything |

`tools/oracle` is not part of the engine: it runs the original with a stand-in `DDRAW.dll` that records its pictures (`docs/oracle.md`, German). Only there is anything hooked.

Fighting and the end of a mission are in `engine/game/combat.cpp`, the computer opponents of the missions in `engine/game/ai.cpp`.

## Data flow

1. `find_pak_folder` looks for the archives below the game folder (installed, GOG or CD layout).
2. `PakSet` indexes all archives once and reads entries on demand.
3. `Films` decodes the film on screen into the same kind of `Image`; its sound goes to `app` as a WAV file in memory. `Game` runs them before the menu and before a new campaign unless the player skips films (`skip_intro` in `roborumble.ini`, `-skipintro`). With a side chosen before (`last_side` in the same file, read and written by `app`) only the logos run, then the doors open on the main menu.
4. `Menu` turns mouse and key events into the next label of a talk and paints the result into an `Image` (0xAARRGGBB) in software, as the original does.
The preview inside it is drawn through the same `Renderer` interface by a second, off screen software renderer that `Menu` owns.
5. `Game` puts that image into a texture or draws the running `Mission`; `app` tells it the size of the window, hands it the window events in its pixels, asks for 60 frames a second and presents what it draws. `Game` places the picture (`layout.h`) and turns the pointer back into 640x480, or into the larger picture of a mission in a wide window.

The contract between the program and a renderer is `engine/gfx/renderer.h`. Both backends must produce the same pixels: pixel centres at x + 0.5, top-left fill rule, vertices snapped to 1/16 pixel, point sampling, wrapping and affine texture coordinates (as the original maps them), a 24 bit depth buffer that grows towards the eye (the later of two equal surfaces wins), `clear_depth` between layers. A vertex carries a light colour that both backends interpolate and multiply onto the texel the same way (`light.hlsl`). The shared rules are in the header (`snap`, `depth_value`, `kTexelNudge`). Projection and clipping at `kNearDepth` happen in the caller; a backend only rasterizes. The mission view hands its triangles over as strips one pixel high (`Row`, `draw_rows()`), built by the row rules of the original (`add_rows()` in `engine/game/preview.cpp`); `gfx_rows_are_their_triangles` holds a row to the pixels of the two triangles it stands for. `gfx_renderers_match` compares the two on test geometry, `preview_renders_every_map` on all 44 maps. The rows of the batches are built on all cores of the machine (blocks of 1024 triangles, `draw_scene()`); the calling thread hands them to the renderer in their order, so the draw order and the pixels are those of one thread. The software renderer collects what is drawn and fills the frame when it is needed: in bands of 32 lines on all cores, every band in the order of the calls, so the pixels are again those of one thread. The main loop runs on a steady clock (not `GetTickCount`, which ticks every 15.6 ms) and waits only for what is left of a frame.

## Rules

- XP: toolset `v141_xp`, 32 bit, static runtime. Direct3D 9 is loaded at run time, nothing newer than XP is linked.
- Only `platform`, `gfx/d3d9_renderer.cpp`, `app` and the tests of the platform include `windows.h`. Everything else builds on macOS too: files are opened through `platform/files.h` (`stream_name()` for the streams).
- Only `assets` knows where bytes come from.
- Tests and agent runs use the background mode (`ROBORUMBLE_BACKGROUND=1` or `-background`): the window is off screen and never activated, there are no dialogs.
- Errors go to `roborumble.log` next to the program.

## Where things are

| I want to | Look at |
|---|---|
| change a talk or the menu picture | `engine/game/`, `tests/test_menu.cpp`, compare with `tools/oracle/scenarios/menu.txt` and `briefing.txt`, `briefing-b.txt` |
| change the build screen or the view's funds, messages and production | `engine/game/shop.cpp`, `tests/test_mission.cpp`, compare with `tools/oracle/scenarios/build.txt` |
| change selection, orders, the map display or the tooltip | `engine/game/command.cpp`, `minimap.cpp`, `tests/test_mission.cpp`, compare with `tools/oracle/scenarios/select.txt` |
| change the end of a mission, the debriefing or saving | `engine/game/game.cpp`, `report.cpp`, `save.cpp`, `tests/test_game.cpp`, compare with `tools/oracle/scenarios/end-won.txt` and `end-lost.txt` |
| change the films, their places or subtitles | `engine/game/films.cpp`, `tests/test_films.cpp`; the decoder: `engine/assets/indeo5.cpp`, `tests/test_video.cpp`, `tools/video_ref.py` |
| change how the autopilot wins a mission | `app/pilot/missions.cpp`, the order of the campaign in `campaign.cpp`, `tests/test_game.cpp` |
| change the recorded video | `app/showcase.cpp`, `engine/platform/mixer.cpp`, `tests/test_showcase.cpp` |
| add a command line switch or a setting | `app/options.cpp`, `tests/test_app.cpp`, and its control in `launcher/roborumble_launcher.cpp` (`tests/test_launcher.cpp` fails without it) |
| read another file format | `engine/assets/`, a case in `tests/` that reads every such file |
| draw something new | `engine/gfx/renderer.h`, both backends |
| add a test | `tests/test_<module>.cpp`, `RE_TEST(name)` or `RE_TEST_DATA(name)` |
| list a feature as done | `progress/features.txt` |

# For coding agents

re-roborumble is a new engine in C++ for Robo Rumble (1998). It reads the data files of the player's own copy and has to behave like the original game. It contains no code from the original programs, hooks nothing and loads no original DLL. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

## Hard limits

- Everything checked in is public, this file too. No credentials, machine names, internal addresses or user paths. What must not go out stays below `.local/` or in `CLAUDE.local.md`.
- Never add game files, unpacked archives, original programs, DLLs or memory dumps.
- Never add decompiler output, also not renamed or translated line by line. Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `rr_soft.exe 0x407450`.
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Do not invent how the original behaves. Look in `docs/`, look it up in a disassembly you have, measure, or ask your user. Keep what is proven apart from what is a guess, and mark a guess as a guess (`assumption:`).
- Do not claim a test, a mission or a screenshot you did not run. Say what is untested.
- Do not open issues or pull requests without your user having read them.

## Build and test

| System | Command |
|---|---|
| Windows | `pwsh -File tools/build.ps1` builds into `.local/bin` and tests (`-NoTest` only builds) |
| macOS | `sh tools/build-mac.sh -t` |
| Before a pull request | Windows `pwsh -File tools/check.ps1`, macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` |

Build and test only through these scripts. Requirements: [docs/building.md](docs/building.md). What only Windows checks: [docs/macos.md](docs/macos.md).

Game data goes to `.local/game/` (CD layout or installed), the GOG version to `.local/game-gog/`; on the Mac also `~/Games/roborumble`. Tests that need data skip themselves without it, so "passed" with many skipped cases says little: report the number of skipped cases. The full run with data plays whole missions and takes long; run the tests of your module first (`roborumble_test <game folder> <part of a test name>`).

Every run of the game or of a test is in background mode (`ROBORUMBLE_BACKGROUND=1`): no visible window, no dialog.

Python runs only as `uv run --no-project python -I <script>`.

## Where things are

| Folder | |
|---|---|
| `engine/assets/` | readers for the game files |
| `engine/game/` | menu, mission, rules, computer opponents |
| `engine/gfx/`, `engine/platform/` | renderers; window, files, sound |
| `app/`, `launcher/` | command line, autopilot (`app/pilot/`), recording; launcher |
| `tests/` | `test_<area>.cpp` |

[docs/architecture.md](docs/architecture.md) has the layers and a table "I want to ... look at ...". The pages [docs/exploration.md](docs/exploration.md) (formats, versions, the original executable), [docs/spielwissen.md](docs/spielwissen.md) (missions, parts, rules), [docs/plan.md](docs/plan.md), [docs/slice.md](docs/slice.md) (check points and picture comparison), [docs/oracle.md](docs/oracle.md) and [docs/quellen.md](docs/quellen.md) (other projects and licenses) are in German. What works and what is missing: [docs/progress.md](docs/progress.md).

| Tool | For |
|---|---|
| `tools/pak.py` | list and unpack the PAK archives |
| `tools/formats.py` | check models and maps |
| `tools/render_map.py` | draw a map from above, a reading check |
| `tools/oracle.ps1`, `tools/oracle/` | start the original unseen and take its pictures, Windows ([docs/oracle.md](docs/oracle.md)) |
| `tools/oracle_compare.py` | compare pictures of the original and the engine |
| `tools/shots.py` | take the gallery of the README again, list in `docs/images/shots.txt`, scenes in `tests/test_gallery.cpp`; needs `uv run --no-project --with pillow` |
| `tools/progress.py --record` | after a full test run: features done, from `progress/features.txt` |
| `tools/guard.py` | hard memory limit for Python scripts (`guard.limit()`) |

Tests of the tools: `tools/test_pak.py`, `tools/test_formats.py`, `tools/test_oracle_compare.py`, `tools/test_oracle_guard.py` (after a build), `tools/test_check_files.py`, `tools/guard.py`.

## Conventions the compiler does not tell you

- The original behaviour is the default or stays selectable. An improvement is an option.
- Every new switch or setting gets its control in `launcher/roborumble_launcher.cpp`, otherwise `tests/test_launcher.cpp` fails. The launcher itself is [anvil](https://github.com/maluramichael/anvil).
- The launcher's title picture, lettering and spine in `launcher/art/` are composed from the game's own art, nothing drawn or generated; the raw art stays below `.local/`. `launcher/art/render.ps1` makes the icon.
- After a visible change take the gallery again and look at the pictures.
- Both renderers show the same picture.
- Linux and macOS build with clang and warnings as errors.
- Code, comments, commit messages and new documentation in English. The older pages in `docs/` are German: keep real umlauts there. No em-dashes anywhere. `docs/progress.*` and the status block in the README are generated, do not edit them.
- One topic per pull request, no unrelated clean-up. Fill in the template, with screenshots when something can be seen.

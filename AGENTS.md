# For coding agents

re-roborumble is an unofficial fan-made engine for Robo Rumble (1998), written from scratch in C++. It reads the data files of the player's own copy and has to behave like the original game. It contains no code from the original programs, hooks nothing and loads no original DLL. People read [CONTRIBUTING.md](CONTRIBUTING.md); this file is the short version for you, plus what you would otherwise search for.

Everything checked in is public, this file too. No credentials, machine names, internal addresses or user paths. What must not go out stays below `.local/` or in `CLAUDE.local.md`.

## Hard limits

- Never add game files, original programs or decompiler output, also not renamed or translated line by line. Your user may decompile their own copy and you may read the result to understand the behaviour. Then write down in words what it does, and write new code from that, in the structure of this engine. Name program and address as the source, for example `rr_soft.exe 0x407450`.
- Never download the game or ask for a download. Without game data, work with the tests that need none.
- Do not invent how the original behaves. Look in `docs/`, measure, or ask your user. Mark what is a guess as a guess, in the code comment and in the pull request.
- Do not claim a test, a level or a screenshot you did not run. Say what is untested.
- Do not open issues or pull requests without your user having read them.

## Build and test

| System | Command |
|---|---|
| Windows | `uv run --no-project python -I tools/build.py` builds into `.local/bin` and tests (`--no-test` only builds) |
| macOS | `sh tools/build-mac.sh -t` |
| Before a pull request | Windows `uv run --no-project python -I tools/check.py`, macOS `sh tools/check.sh`; everywhere `uv run --no-project python -I tools/check_files.py` |

Build and test only through these scripts. Requirements: [docs/building.md](docs/building.md). What only Windows checks: [docs/macos.md](docs/macos.md).

Game data goes to `.local/game/` (CD layout or installed), the GOG version to `.local/game-gog/`; on the Mac also `~/Games/roborumble`. Tests that need data skip themselves without it, so "passed" with many skipped cases says little: report the number of skipped cases. The full run with data plays whole missions; `tools/build.py` and `tools/run_tests.py` run one process per case, up to eight at once and no more than the cores (about 4 minutes instead of 17). A case that fails only after another one, on a cache or a global the earlier one left behind, shows only in one process: with game data run `tools/build.py --one-process` once before a pull request that touches shared state. Run the tests of your module first: `uv run --no-project python -I tools/run_tests.py <part of a test name>` (or `roborumble_test <game folder> <part of a test name>`, one process). `uv run --no-project python -I tools/affected.py` lists the cases your change can break, each with its reason, `--run` builds and runs them (`--explain <case>`, `--full`; how it chooses: the head of [tools/affected.py](tools/affected.py)).

Every run of the game or of a test is in background mode (`ROBORUMBLE_BACKGROUND=1`): no visible window, no dialog.

Python runs only as `uv run --no-project python -I <script>`.

## Where things are

| Folder | |
|---|---|
| `engine/assets/` | readers for the game files |
| `engine/game/` | menu, mission, rules, computer opponents |
| `engine/gfx/`, `engine/platform/` | renderers; window, files, sound |
| `app/`, `launcher/` | command line, autopilot (`app/pilot/`), recording; launcher |
| `setup/` | the Windows installer, a description for `anvil::setup` |
| `tests/` | `test_<area>.cpp` |

[docs/architecture.md](docs/architecture.md) has the layers and a table "I want to ... look at ...". The pages [docs/exploration.md](docs/exploration.md) (formats, versions, the original executable), [docs/spielwissen.md](docs/spielwissen.md) (missions, parts, rules), [docs/plan.md](docs/plan.md), [docs/slice.md](docs/slice.md) (check points and picture comparison), [docs/oracle.md](docs/oracle.md) and [docs/quellen.md](docs/quellen.md) (other projects and licenses) are in German. What works and what is missing: [docs/progress.md](docs/progress.md).

| Tool | For |
|---|---|
| `tools/pak.py` | list and unpack the PAK archives |
| `tools/formats.py` | check models and maps |
| `tools/render_map.py` | draw a map from above, a reading check |
| `tools/oracle.py`, `tools/oracle/` | start the original unseen and take its pictures, Windows ([docs/oracle.md](docs/oracle.md)) |
| `tools/oracle_compare.py` | compare pictures of the original and the engine |
| `tools/shots.py` | take the gallery of the README again, list in `docs/images/shots.txt`, scenes in `tests/test_gallery.cpp`; needs `uv run --no-project --with pillow` |
| `tools/progress.py --record` | after a full test run: features done, from `progress/features.txt` |
| `tools/run_tests.py` | the test program with one process per case, several at once; writes `.local/bin/test-results.json` after a full run |
| `tools/guard.py` | hard memory and time limit (`guard.limit()`, `guard.run()`) |
| `tools/check_family.py` | layout, root files, documents, issue forms and tools as in all our game engines; exceptions with a reason in `tools/family.txt` |
| `tools/sauber.py` | the text rules and layers against the baseline (`--gate`, `--update` writes it) |
| `tools/anvil_first.py` | find code that anvil already offers, exceptions in `tools/anvil_first.txt` |
| `cmake/Version.cmake` | the version of a build: the tag of HEAD, else `dev-<commit>` |
| `tools/build_setup.py` | build the programs and `.local/bin/re-roborumble-setup.exe`; `--portable` also `.local/bin/re-roborumble-<version>-portable.zip`, Windows |
| `tools/linux_package.py` | `build`: the Linux archive in a container, `try`: start it on another distribution; needs Docker |
| `tools/release.py` | check and set the tag `v<version>` on the pushed master, GitHub then publishes the release with `tools/release-notes.md`; `--dry-run` only checks |
| `tools/anvil_bump.py` | raise the anvil pin in `CMakeLists.txt`, build and test, put the old tag back if that fails |

Tests of the tools: `tools/test_pak.py`, `tools/test_formats.py`, `tools/test_oracle_compare.py`, `tools/test_oracle_guard.py` (after a build), `tools/test_check_files.py`, `tools/test_tools.py` (build, check, oracle and icon scripts), `tools/test_check_unused_parameters.py`, `tools/test_anvil_bump.py`, `tools/test_release.py`, `tools/test_linux_package.py`, `tools/test_doc_check.py`, `tools/test_guard.py`, `tools/test_sauber.py`, `tools/test_run_tests.py`.

## Code quality

Write simple, direct code that reads from top to bottom, and leave every place you work in a little cleaner than you found it. Read these two before larger work, they hold for all our game engines: [50 C++ mistakes and how to avoid them](https://github.com/maluramichael/anvil/blob/master/docs/cpp-rules.md) and [clean code](https://github.com/maluramichael/anvil/blob/master/docs/clean-code.md) (structure, managers, ECS, call chains, comments). What this file says about this project goes first.

- Search before you write: use or extend the helper that exists. The same logic or value in two places becomes one, when both change for the same reason.
- Do not let huge files and functions grow. Put new code into a file of its own and move out the part you work on, by topic.
- Every resource has one owner that frees it. No `new`, `delete` or `malloc`, a raw pointer never owns, every member has a value where it is declared.
- Game files, saves and network data are untrusted: check sizes, counts, offsets and nesting before you allocate, index or loop. Broken data throws an exception that names the file, it never crashes.
- No chains like `a->b()->c()->d()`: pass in what is needed. Name a class after what it does, not `Manager`, `Helper` or `Util`.
- A variable earns its line when it names something new, is used more than once or is expensive. No leftovers in the diff.
- A comment says only what the code cannot: a trap, a reason, the source of a fact, an oddity of the original. Never what the next line does. Comments get old, so read the code itself, and change or delete the comment together with the code.
- A clean-up changes no behaviour and gets its own commit. Anything larger or elsewhere: tell your user and suggest a pull request of its own.
- Changed a lot? Run the tests of the modules you changed and of those that use them, and compare with the state before. A test that passed before and fails now is yours to fix, not to adapt or skip.
- Everything others see is in English: code, names, comments, commits, branches, issues, pull requests, reviews, messages to other developers and their agents. What you talk about with your own user is up to you.

## Conventions the compiler does not tell you

- No unpacked archives, DLLs or memory dumps in the repo either.
- Besides `docs/`, a disassembly you have tells how the original does something. A guess in a comment starts with `assumption:`.
- A new reader of a game file gets its line in `tests/test_broken_files.cpp`. Numbers of text files go through `real_number` and `whole_number` (`engine/assets/text.h`).
- `tools/sauber.py` keeps the text rules and the clang-tidy findings of today in `.sauber-basis.json` and lets no file get worse: remove a finding where you work.
- The original behaviour is the default or stays selectable. An improvement is an option.
- Every new switch or setting gets its control in `launcher/roborumble_launcher.cpp`, otherwise `tests/test_launcher.cpp` fails. The launcher itself is [anvil](https://github.com/maluramichael/anvil).
- The launcher's title picture, lettering and spine in `launcher/art/` are composed from the game's own art, nothing drawn or generated; the raw art stays below `.local/`. `launcher/art/render.py` makes the icon.
- After a visible change take the gallery again and look at the pictures.
- Both renderers show the same picture.
- Linux and macOS build with clang and warnings as errors.
- Code, comments, commit messages and new documentation in English. The older pages in `docs/` are German: keep real umlauts there. No em-dashes anywhere. `docs/progress*` and the status block in the README are generated, do not edit them.
- One topic per pull request. Clean-up of the code you touch belongs to it as its own commit, other clean-up does not ([Code quality](#code-quality)). Fill in the template, with screenshots when something can be seen.

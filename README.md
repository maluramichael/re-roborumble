<div align="center">

<img src="docs/images/banner.jpg" alt="Robo Rumble, unofficial fan-made engine written in C++, with a robot and two commanders of the game" width="100%">

# re-roborumble

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-roborumble) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-roborumble) [![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-roborumble)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**An unofficial fan-made engine for Robo Rumble (1998), open source and written from scratch in C++.**

Built by fans of the game, with no connection to the original developers or publishers.

Two arms makers fight on Mars for one contract. You build the robots.<br>
Bring your own copy of the game, the engine does the rest.

**[Build it](docs/building.md)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Progress](docs/progress.md) · [Roadmap](https://github.com/maluramichael/re-games) · [All our games](https://games.devnetik.de)

</div>

> [!NOTE]
> **This is an unofficial fan project.** It is not affiliated with or endorsed by the original developers or publishers. All game names and trademarks belong to their owners.
>
> The engine is new C++ code, written from scratch. This repository contains no game files: the engine reads your own copy of the game.

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** All 16 Red Star missions and Terraflux missions 1 to 7. After you win Terraflux 7, the campaign opens the briefing for mission 8.
>
> **Testers and helpers wanted.** Do you remember how Robo Rumble played? Play a mission next to the original and tell us what is off: speeds, health and damage, the enemies, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-roborumble).

## What you get

- **The Red Star campaign from start to end**: 16 missions with their computer opponents, films and credits.
- **Storm Drain** is a bonus mission across flooded service tunnels. Tick **Play Storm Drain** in the launcher or run
  `roborumble -storm-drain`. Destroy the pumping station and its guards.
- **The original's rules**: damage, range, reload times, prices and production times as in the original game.
- **Your own robots**: weapons on legs, boosters, alien bonuses, the professor's shop and the slot machine.
- **On the graphics card or in software**: Direct3D 9 on Windows, OpenGL on macOS and Linux, and a software renderer, with the same picture but for a handful of pixels.
- **Full screen at your resolution** (`Alt+Enter`): a mission fills the screen and shows more of the map; the original's 4:3 picture is one setting away.
- **Modern controls** as an option: right click orders, wheel zoom, WASD and attack-move, with keys you choose.
- **Frame rate display** with `Ctrl+F11`, off by default.
- **Saves** between missions.
- **A launcher** with a control for every setting. No admin rights needed.

## Status

<!-- status:start -->
**172 of 186 known features tested.** As of 31 Dec 2026, details in [docs/progress.md](docs/progress.md).

<p align="center">
<picture>
<source media="(prefers-color-scheme: dark)" srcset="docs/progress-dark.svg">
<img src="docs/progress.svg" alt="172 of 186 known features tested" width="100%">
</picture>
</p>
<!-- status:end -->

Take these numbers with a grain of salt. "Known" is our own list of what the game can do, and we have surely missed things. "Tested" means an automated test passes, not that it feels like the original. Found something that is not on the list? Tell us.

Terraflux missions 8 to 16 load without their mission rules or opponents. Multiplayer and the map editor are still missing.

## Your ideas wanted

This is our own engine, so we can build whatever we want. Tell us what you would love to see, on [Discord](https://malura.de/go/discord?ref=re-roborumble) or as an [issue](https://github.com/maluramichael/re-roborumble/issues/new/choose). No idea is too weird.

The goal: as close to the original as we can get, with cool extras you can switch on if you like, and everything open to extend. What we are aiming for:

- **Mods**: change and extend the game without touching the engine.
- **Modern systems**: today's screens, controls and hardware.
- **Quality of life**: the small things you always missed back then.
- **Runs everywhere**: from Windows XP up to current Windows, plus Linux and macOS.

## Screenshots

<!-- gallery:start -->
<table>
<tr>
<td width="50%"><img src="docs/images/battle.jpg" alt="Rocket fire between two lines of robots in mission 5, set up for the picture"><br>Rocket fire between two lines of robots in mission 5, set up for the picture</td>
<td width="50%"><img src="docs/images/army.jpg" alt="A selected army with its life bars beside the own base in mission 4"><br>A selected army with its life bars beside the own base in mission 4</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/build.jpg" alt="The build screen: weapons left, legs right, the values of the part under the pointer"><br>The build screen: weapons left, legs right, the values of the part under the pointer</td>
<td width="50%"><img src="docs/images/crossfire.jpg" alt="A fight in mission 9 with the small map, money and base energy"><br>A fight in mission 9 with the small map, money and base energy</td>
</tr>
<tr>
<td width="50%"><img src="docs/images/water.jpg" alt="A fight at the own base among the water and pipes of mission 6"><br>A fight at the own base among the water and pipes of mission 6</td>
<td width="50%"><img src="docs/images/menu.jpg" alt="The main menu in the briefing room"><br>The main menu in the briefing room</td>
</tr>
</table>
<!-- gallery:end -->

Drawn by the engine from the data of the German release, with its software renderer. Some scenes are set up for the picture: robots are placed on the map instead of being built, and then act by the rules of the engine.

## Get started

1. Download the [latest release](https://github.com/maluramichael/re-roborumble/releases/latest). On Windows, run `re-roborumble-setup.exe` (for you only, no administrator rights) or extract the `-portable.zip` archive into a writable folder. On Linux, extract `re-roborumble-linux-x86_64.tar.gz`.
2. Choose your Robo Rumble folder (CD layout, installed or GOG) in the setup, or in the launcher `re-roborumble-launcher.exe`.
3. Press Play in the launcher.

Everything else is in the [manual](docs/manual.md).

### Systems, editions and help

- **Windows**: XP and later, including 64 bit Windows 10 and 11 (the programs are 32 bit).
- **Linux and Steam Deck** (x86_64, from the first release on): unpack `re-roborumble-linux-x86_64.tar.gz` into a folder you may write to, start `./re-roborumble-launcher`, choose the folder of your copy of the game and press Play. No Wine or Proton: on a Steam Deck do this in Desktop Mode. It needs glibc 2.28 or newer and OpenGL 3.3 (or draws in software), SDL is built in. Not yet played on a desktop or a Deck. Building it yourself: [notes](docs/building.md#linux).
- **macOS** (Apple Silicon): no download yet, [build it from source](docs/macos.md).
- **Editions**: the engine is developed and tested with the German CD release. The German GOG version 1.08 holds the same data apart from one setting and comes without films. English, Polish and other editions have not been tried. A file that not every edition has (films, music) is left out and the log names it.
- **The log**: `roborumble.log` beside the program, in the launcher the button "Open the log". Settings and saved games lie there too; if that folder cannot be written, all of them are in your user folder (`%APPDATA%\re-roborumble` on Windows). It starts with the version, your system and the game folder.
- **Report a problem**: [open an issue](https://github.com/maluramichael/re-roborumble/issues/new/choose) and attach that file.

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, controls, saves, command line |
| [Building](docs/building.md) | tools, tests, screenshots, looking into the data |
| [Testing](docs/testing.md) | what can be played and what to look at |
| [Contributing](CONTRIBUTING.md), [AGENTS.md](AGENTS.md) | how to take part, rules of this repository |
| [Architecture](docs/architecture.md) | how the engine is built |
| [macOS](docs/macos.md) | the native Mac build |
| [Exploration](docs/exploration.md), [Missions](docs/spielwissen.md), [Plan](docs/plan.md) | file formats, missions and parts, plan of the engine (German) |
| [Oracle](docs/oracle.md), [Slice](docs/slice.md) | recording the original, check points and picture comparison (German) |
| [Sources](docs/quellen.md) | other projects and their licenses (German) |
| [All documents](docs/README.md) | index of the docs |

## Contributors

Playing a mission and writing down what is off counts as much as code. Everyone who helps gets a place here.

AI tools are welcome, for code, texts and research. The same rules hold as without them: you have run it, you can explain it, and the code is written for this engine, not pasted from a decompiler.

<!-- contributors: one <td> per person, GitHub login and what they did (code, testing, translation, research). Ask first. -->
<table>
<tr>
<td align="center"><a href="https://github.com/maluramichael"><img src="https://github.com/maluramichael.png?size=96" width="72" height="72" alt="maluramichael"><br><sub><b>maluramichael</b></sub></a><br><sub>code</sub></td>
<td align="center"><a href="docs/testing.md"><b>You?</b></a><br><sub>testing, code,<br>translation</sub></td>
</tr>
</table>

## More games

Robo Rumble is one of the classics we write fan engines for. You can find all of them on [games.devnetik.de](https://games.devnetik.de). The [roadmap](https://github.com/maluramichael/re-games) shows what works in which game and what is planned.

## Legal

This repository contains no code from the original programs and no game files; the banner, the launcher pictures and the screenshots show artwork of the original game. Robo Rumble and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them.

Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Third party parts: [THIRD_PARTY.md](THIRD_PARTY.md).

<div align="center">

<img src="docs/images/banner.jpg" alt="Robo Rumble, an open-source engine written in C++, with a robot and two commanders of the game" width="100%">

# re-roborumble

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-roborumble) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-roborumble) [![Join the Discord](https://malura.de/assets/badge/discord.svg)](https://malura.de/go/discord?ref=re-roborumble)
<!-- links:end -->
[![License: Apache-2.0](https://img.shields.io/badge/license-Apache--2.0-blue.svg)](LICENSE)

**An open-source engine for Robo Rumble (1998), written from scratch in C++.**

Two arms makers fight on Mars for one contract. You build the robots.<br>
Bring your own copy of the game, the engine does the rest.

**[Build it](docs/building.md)** · [Manual](docs/manual.md) · [Help test](docs/testing.md) · [Progress](docs/progress.md)

</div>

> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably the whole Red Star campaign, all 16 missions. The Terraflux campaign and multiplayer are missing. There is no release yet, so you have to build it.
>
> **We need testers and helpers.** [Play a bit and tell us what breaks](docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-roborumble).

## Testers wanted

Do you remember how Robo Rumble played? Play a mission next to the original and tell us what is off: speeds, health and damage, the enemies, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](docs/testing.md)

## What you get

- **The Red Star campaign from start to end**: 16 missions with their computer opponents, films and credits.
- **The original's rules**: damage, range, reload times, prices and production times as in the original game.
- **Your own robots**: weapons on legs, boosters, alien bonuses, the professor's shop and the slot machine.
- **Two renderers**: Direct3D 9 and a software renderer that give the same picture but for a handful of pixels.
- **Full screen at your resolution** (`Alt+Enter`): a mission fills the screen and shows more of the map; the original's 4:3 picture is one setting away.
- **Modern controls** as an option: right click orders, wheel zoom, WASD and attack-move, with keys you choose.
- **Saves** between missions.
- **A launcher** with a control for every setting. No admin rights needed.

## Status

<!-- status:start -->
**Features: 162 of 184 (88 %).** Data 8/8, Platform 5/5, Audio and video 8/8, Menus 14/14, Economy 9/9, Build screen 5/5, Battle 23/23, Camera 13/13, Firepower chassis 9/9, Brainpower chassis 8/8, Firepower weapons 11/11, Brainpower weapons 8/8, Boosters 9/9, Alien bonuses 4/4, Terrain 7/7, Firepower campaign 17/17, Brainpower campaign 0/16, Multiplayer 0/4, Editor 0/1, Comfort 4/5. As of 2026-12-28 09:52, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

The numbers count features with a passing test, not how close the game feels to the original.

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

1. [Build the engine](docs/building.md).
2. Put `re-roborumble-launcher.exe` and `roborumble.exe` into your Robo Rumble folder: CD layout, installed or GOG.
3. Start the launcher and press Play.

It is made for Windows XP and later and developed against the German releases. It also builds on a Mac ([notes](docs/macos.md)). Everything else is in the [manual](docs/manual.md).

## Documentation

| Document | What is in it |
|---|---|
| [Manual](docs/manual.md) | setup, launcher, controls, saves, command line |
| [Building](docs/building.md) | tools, tests, screenshots, looking into the data |
| [Testing](docs/testing.md) | what can be played and what to look at |
| [Contributing](CONTRIBUTING.md), [AGENTS.md](AGENTS.md) | how to take part, rules of this repository |
| [Architecture](docs/architecture.md) | how the engine is built |
| [macOS](docs/macos.md), [Exploration](docs/exploration.md), [Missions](docs/spielwissen.md), [Plan](docs/plan.md) | native build, file formats, missions and parts (German) |
| [Sources](docs/quellen.md) | other projects and their licenses (German) |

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

## Legal

This repository contains no code from the original programs and no game files; the banner, the launcher pictures and the screenshots show artwork of the original game. Robo Rumble and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them.

Licensed under Apache-2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE). Third party parts: [THIRD_PARTY.md](THIRD_PARTY.md).

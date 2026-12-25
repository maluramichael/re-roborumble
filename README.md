# re-roborumble

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-roborumble) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-roborumble)
<!-- links:end -->

An own engine for Robo Rumble (Metropolis Software / TopWare, 1998), written in C++ for Windows XP and later. It reads the data files of your own copy of the game. It contains no code from the original executables and no game data.

<!-- status:start -->
**Features: 135 of 184 (73 %).** Data 7/8, Platform 4/5, Audio and video 4/8, Menus 8/14, Economy 9/9, Build screen 5/5, Battle 21/23, Camera 8/13, Firepower chassis 8/9, Brainpower chassis 6/8, Firepower weapons 11/11, Brainpower weapons 8/8, Boosters 9/9, Alien bonuses 4/4, Terrain 5/8, Firepower campaign 17/17, Brainpower campaign 0/16, Multiplayer 0/4, Editor 0/1, Comfort 1/4. As of 2026-12-25 13:46, details in [docs/progress.md](docs/progress.md).

![Progress](docs/progress.svg)
<!-- status:end -->

## Screenshots

Drawn by the engine from the data of the German release, with its software renderer. Some scenes are set up for the picture: robots are placed on the map instead of being built, and then act by the rules of the engine.

<!-- gallery:start -->
| | |
|---|---|
| ![Rocket fire between two lines of robots in mission 5, set up for the picture](docs/images/battle.jpg)<br>Rocket fire between two lines of robots in mission 5, set up for the picture | ![A selected army with its life bars beside the own base in mission 4](docs/images/army.jpg)<br>A selected army with its life bars beside the own base in mission 4 |
| ![The build screen: weapons left, legs right, the values of the part under the pointer](docs/images/build.jpg)<br>The build screen: weapons left, legs right, the values of the part under the pointer | ![A fight in mission 9 with the small map, money and base energy](docs/images/crossfire.jpg)<br>A fight in mission 9 with the small map, money and base energy |
| ![A fight at the own base among the water and pipes of mission 6](docs/images/water.jpg)<br>A fight at the own base among the water and pipes of mission 6 | ![The main menu in the briefing room](docs/images/menu.jpg)<br>The main menu in the briefing room |
<!-- gallery:end -->

## Status

The first mission of Red Star can be played to its end. The first start begins with the president's talk and the choice of the side (Red Star or Terraflux), then comes the briefing room: the talks, the main menu with the robot, and the briefing of the first mission with its map preview. The chosen side is remembered (`last_side` in `roborumble.ini`), and every later start opens the doors straight onto the main menu, as the original does. "New campaign" starts again from the intro. With films switched on, the logos come before all of this and the intro before the president. Starting the mission shows its map in 3D: the flight to your base with its vortex, then scrolling, turning, zooming and tilting. The robots of the enemy wait until one of them sees you, then all of them attack. You build your own robots on the build screen (`Space`) from the chain gun or rocket launcher and two legs, at the original price and production time, select them with a click or a frame, group them (`Shift` and `1` to `6`) and send them with a click on the ground or attack with a click on an enemy; the right button deselects. Robots aim and fire on their own at enemies in range and sight, with the damage, range and reload times of the original. More than two lost robots lose the mission, destroying all enemies wins it; `Enter` ends it, and `Shift`+`W`+`N` or `Shift`+`L`+`S` win or lose at once, as in the original. A lost mission starts over. A victory brings the report of your advisor, pays the bonuses of the original into your account and lets you save the campaign and load it again; the saved games are the engine's own files (`rr-save1.txt` to `rr-save9.txt` next to the program), those of the original are not read. The second and third missions play against their own computer opponents as well; the third adds the alien bonuses, the eraser and the caterpillar legs. The fourth is the convoy: destroy its escort and leave the carrier of the prototype alive, with the mine spreader as a new head, and floor switches that hold gates open while a robot stands on them. Missions five to eight add fans, water and acid, the magneton, the buzzer, four tires, the oiler, a third base behind a gate and tunnels. Missions nine and ten add the force field, the amphibian, the computer's hovercraft and robots with alien bonuses that run when outnumbered. Mission eleven is the assault on three bases that build cubes, mission twelve the hunt for fleeing jet cars with no base on either side. Missions thirteen to fifteen add rail cars on switches, the nuke, the disturber, then an enemy with the whirlwind that carries your robots off and the infector that makes them ill, and camouflage for sale at the professor. Mission sixteen is the last one: three alien robots that nothing destroys walk to the super weapon and open the way themselves, behind switches pressed by five robots at once and a laser shield. A film comes before it, another after it is won or lost, then the credits and the last talks in the hideout: the Red Star campaign can be played to its end. They find their way as in the original. The small map at the top right turns with the view: a click on it sends the selected robots there, a right click jumps the camera. Resting the pointer on a robot names its weapon and legs, the robots answer with their sounds, their weapons are heard, every hit bursts on its target, and tip lines at the bottom say what to do next. Multiplayer and the settings menu are reported as not built yet. It draws with Direct3D 9 or with its own software renderer; on the game data they agree on all but a handful of pixels.

## Running it

![The launcher: the box with a screenshot of the game, Play on it, and the settings beside it](docs/images/launcher.png)

Put `re-roborumble-launcher.exe` and `roborumble.exe` into your Robo Rumble folder and start the launcher. It finds the game, keeps the settings in `roborumble.ini` (films, side, renderer) and starts the game. It also finds the GOG version when it stands somewhere else, and remembers another folder you choose.

`roborumble.exe` works without the launcher too: put it into your Robo Rumble folder and start it. It finds the data of an installed copy, the GOG version and the CD layout. The menu is played with the mouse; the arrow keys and `Enter` work too, `Esc` skips the president's talk, and in the briefing room it asks to quit.

The logos and intro films are skipped by default. Set `skip_intro = 0` in `roborumble.ini` next to the program to see them as the original shows them: the logos at every start, the intro on the first start and after "New campaign"; a click, `Esc` or `Space` ends the logos or the intro. The GOG version comes without films.

| Switch | Effect |
|---|---|
| `-data <folder>` | game folder, if the program is somewhere else |
| `-renderer d3d9\|gdi\|auto` | default: `renderer` of `roborumble.ini`, else `auto`: Direct3D 9, software if that fails |
| `-shot <file.png>` | write one frame to a PNG and quit, window hidden |
| `-quit <frames>` | quit after that many frames, window hidden |
| `-background` | window off screen, no dialogs; films run as in the original, every start is a first one and `roborumble.ini` is not read |
| `-ini <file>` | read and write the settings in this file, in the background too |
| `-skipintro` | no logos and intro films |

## Building

Visual Studio 2022 with the components "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support for VS 2017 (v141)", CMake 3.20 or later.

```
pwsh -File tools/build.ps1          # build into .local/bin and run the tests
pwsh -File tools/check.ps1          # format, lint, tests with AddressSanitizer
pwsh -File tools/shots.ps1          # take the screenshots above again (needs game data)
```

On macOS (Apple Silicon) it builds natively with clang and SDL2 and draws in software: `sh tools/build-mac.sh -t`, see [docs/macos.md](docs/macos.md).

Tests that need game data look for it in `.local/game` and are skipped without it. One of them plays the first mission with mouse and keyboard events only, from the start of the program to the debriefing, and wins it. How the code is laid out: [docs/architecture.md](docs/architecture.md).

## Tools

Python scripts for looking into the data, run with [uv](https://docs.astral.sh/uv/). The German CD release and the German GOG version 1.08 were compared and hold the same data apart from one setting.

```
uv run --no-project python -I tools/pak.py extract "<game folder>/DATA/DATA/PAK" .local/pak
uv run --no-project python -I tools/formats.py .local/pak
uv run --no-project python -I tools/render_map.py .local/pak a-01 .local/a-01.png
```

The extracted files stay on your machine; do not commit them.

## Documentation

The notes on formats, plan and game facts are in German.

- [docs/architecture.md](docs/architecture.md): layers and where things are
- [docs/exploration.md](docs/exploration.md): file formats, versions, the original executable
- [docs/plan.md](docs/plan.md): the way to a playable first mission
- [docs/spielwissen.md](docs/spielwissen.md): missions, parts and rules, with sources
- [docs/quellen.md](docs/quellen.md): existing projects and their licenses
- [docs/progress.md](docs/progress.md): progress per area

## Legal

Robo Rumble and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.

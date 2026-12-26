# Manual

## Setup

You need your own copy of Robo Rumble: the CD layout, an installed copy or the GOG version. There is no release of the engine to download yet, so [build it](building.md) first.

Put `re-roborumble-launcher.exe` and `roborumble.exe` into your Robo Rumble folder and start the launcher.

## Launcher

![The launcher: the picture built from the art of the game on the left, the settings and the game folder on the right](images/launcher.png)

The launcher finds the game, keeps the settings in `roborumble.ini` (films, side, renderer) and starts the game. It also finds the GOG version when it stands somewhere else, and remembers another folder you choose.

`roborumble.exe` works without the launcher too: put it into your Robo Rumble folder and start it.

## Start

The first start begins with the president's talk and the choice of the side (Red Star or Terraflux), then comes the briefing room with its talks, the main menu and the briefing of the next mission with a preview of its map. The chosen side is remembered (`last_side`), and later starts open straight onto the main menu, as the original does. "New campaign" starts again from the intro.

Only the Red Star campaign can be played so far.

The logos and intro films are skipped by default. Set `skip_intro = 0` in `roborumble.ini` to see them as the original shows them: the logos at every start, the intro on the first start and after "New campaign". A click, `Esc` or `Space` ends them. The GOG version comes without films.

## Controls

The menu is played with the mouse. The arrow keys and `Enter` work too, `Esc` skips the president's talk, and in the briefing room it asks to quit.

| In a mission | Keys and mouse |
|---|---|
| Scroll | arrow keys, or the pointer at the edge of the screen |
| Turn the view | `Del`, `Page Down` |
| Zoom | `Insert`, `Page Up` |
| Tilt | `Home`, `End` |
| Turn the view to the nearest quarter | `Enter` |
| Build screen | `Space` |
| Select robots | click, or pull a frame; `Ctrl` and click adds one |
| Deselect | right button |
| Walk, attack | click on the ground, click on an enemy |
| Store a group, select it | `Shift` and `1` to `6`, then `1` to `6` |
| Small map, top right | click: send the selected robots there; right click: move the camera there |
| End a won or lost mission | `Enter` |
| Win or lose at once, as in the original | `Shift`+`W`+`N`, `Shift`+`L`+`S` |

Resting the pointer on a robot names its weapon and legs. Tip lines at the bottom say what to do next.

## Saves

A victory brings the report of your advisor, pays the bonuses into your account and lets you save the campaign. The saved games are the engine's own files, `rr-save1.txt` to `rr-save9.txt` next to the program. Those of the original are not read.

## Command line

| Switch | Effect |
|---|---|
| `-data <folder>` | game folder, if the program is somewhere else |
| `-renderer d3d9\|gdi\|auto` | default: `renderer` of `roborumble.ini`, else `auto`: Direct3D 9, software if that fails |
| `-shot <file.png>` | write one frame to a PNG and quit, window hidden |
| `-quit <frames>` | quit after that many frames, window hidden |
| `-background` | window off screen, no dialogs; films run as in the original, every start is a first one and `roborumble.ini` is not read |
| `-ini <file>` | read and write the settings in this file, in the background too |
| `-skipintro` | no logos and intro films |

## When something goes wrong

Errors are written to `roborumble.log` next to the program. A [report](https://github.com/maluramichael/re-roborumble/issues/new/choose) with that file helps.

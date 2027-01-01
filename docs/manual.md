# Manual

re-roborumble is an unofficial fan-made engine for Robo Rumble. It brings no game files, you play with your own copy of the game.

## Setup

You need your own copy of Robo Rumble in the CD layout, as an installed copy or from GOG. [Releases](https://github.com/maluramichael/re-roborumble/releases/latest) include `re-roborumble-setup.exe` and a portable zip for Windows, plus `re-roborumble-linux-x86_64.tar.gz` for Linux. On macOS, [build from source](macos.md).

**Windows, setup:** run `re-roborumble-setup.exe`, choose your Robo Rumble folder and press Install. It installs for you only, without administrator rights, adds links to the Start menu and, if you want, the desktop, and the launcher starts with that folder. Uninstall it in the Windows list of installed apps: your saved games and settings stay in the install folder. The setup and its programs are not signed, so Windows SmartScreen may warn: "More info", then "Run anyway". Silent installation: `/S /game <folder>`.

**Windows, portable:** extract the zip anywhere you can write to, start `re-roborumble-launcher.exe` and choose your Robo Rumble folder. Putting the two programs into the folder of the game works too. On Linux the programs have no `.exe`, see [building.md](building.md#linux).

## Launcher

![The launcher: the picture built from the art of the game on the left, the settings and the game folder on the right](images/launcher.png)

The launcher finds the game, keeps the settings in `roborumble.ini` and starts the game. It also finds the GOG version when it stands somewhere else, and remembers another folder you choose.

Settings, saved games, screenshots and `roborumble.log` lie beside the program. If that folder cannot be written (installed under Program Files, a read-only medium), they lie in your user folder instead: `%APPDATA%\re-roborumble` on Windows, `~/Library/Application Support/re-roborumble` on macOS, `~/.config/re-roborumble` (or `$XDG_CONFIG_HOME/re-roborumble`) on Linux. Nothing is moved or copied between the two. "Open the log" and "Open the saved games" in the launcher open the right one.

| Page | Settings |
|---|---|
| Game | skip the intro, side, cheats (the teleporter), close the launcher when the game starts, scroll, turning and zoom speed, open the log, open the saved games |
| Picture | renderer, window mode, window size, fill the screen in missions, borders, smooth textures, mip-maps, shadows of robots, gamma, performance display and its corner |
| Sound | music, effects, swap left and right |
| Controls | menu key, modern controls and their six keys |

Switches that count for one start only (screenshot then quit, quit after frames, record the campaign as a video, another settings file) have no control: see [command line](#command-line), or hand one through the launcher with `-set`, for example `re-roborumble-launcher -set -quit=60`.

The camera speeds are `scroll_speed` (default 55), `rotate_speed` and `zoom_speed` (default 50) in `roborumble.ini`, each 0 to 100.

`roborumble.exe` works without the launcher too: put it into your Robo Rumble folder and start it.

## Start

The first start begins with the president's talk and the choice of the side (Red Star or Terraflux), then comes the briefing room with its talks, the main menu and the briefing of the next mission with a preview of its map. The chosen side is remembered (`last_side`), and later starts open straight onto the main menu, as the original does. "New campaign" starts again from the intro.

Only the Red Star campaign can be played so far.

The logos and intro films are skipped by default. Set `skip_intro = 0` in `roborumble.ini` to see them as the original shows them: the logos at every start, the intro on the first start and after "New campaign". A click, `Esc` or `Space` ends them. The GOG version comes without films.

## Window and full screen

The game starts in a window, at the largest whole multiple of 640x480 that fits your desktop. `Alt+Enter` switches to full screen and back and remembers it. Full screen is a window without a frame at the resolution of the screen: the mode of the display stays as it is.

The original draws 640x480. The menus, talks, films and the build screen keep that picture: enlarged by whole factors where that leaves less than a tenth unused, in the middle. Beside it stands the same picture, blurred and dark, or black. A mission uses the same factor and fills the rest of the screen: you see more of the map, and the money, the small map, the energy bar and the tips stand in the corners of the screen. In a window of 640x480 everything is drawn as before.

| `roborumble.ini` | |
|---|---|
| `window` | `windowed` (default) or `borderless`, the full screen |
| `width`, `height` | size of the window, `0` and `0` (default) for automatic, for example `1600` and `900`; the full screen takes that of the screen |
| `wide_view` | `1` (default) or `0`: a mission keeps the 4:3 picture of the original, with black around it |
| `borders` | what stands beside the menus, talks, films and the build screen: `blur` (default), the picture itself blurred, or `black` |

A file written by an older version (`window_mode`, `resolution`, `sound_volume`, the menu key as a number) still counts, and the launcher and the menu write today's names when they save.

All five are in the launcher and behind `F10` too (width and height as one row), where they count at once. In full screen the pointer stays on that screen while a mission is played, so its edges scroll on a desk with two screens.

The original came as a software version and as one for 3D cards. The game looks like the software version; what the other one added can be switched on, on the page Display of the options, with a key in a mission, behind `F10`, in the launcher or here:

| `roborumble.ini` | Key | |
|---|---|---|
| `texture_filter` | `F` | `1`: smooth textures instead of square texels |
| `mipmaps` | `M` | `1`: smaller textures for what is far away, so that it flickers less |
| `robot_shadows` | `S` | `1`: shadows below the robots. With the modern controls `S` moves the view, take the options then |
| `gamma` | | 0 to 100; 25 (default) changes nothing, more is brighter |

All of them count at once.

## Controls

The menu is played with the mouse. The arrow keys and `Enter` work too, `Esc` skips the president's talk, and in the briefing room it asks to quit.

| In a mission | Keys and mouse |
|---|---|
| Scroll | arrow keys, or the pointer at the edge of the screen |
| Turn the view | `Del`, `Page Down` |
| Zoom | `Insert`, `Page Up` |
| Tilt | `Home`, `End` |
| Turn the view to the nearest quarter | `Enter` |
| Smooth textures, mip-maps, shadows of robots | `F`, `M`, `S` |
| Build screen | `Space` |
| Select robots | click, or pull a frame; `Ctrl` and click adds one |
| Deselect | right button |
| Walk, attack | click on the ground, click on an enemy |
| Store a group, select it | `Shift` and `1` to `6`, then `1` to `6` |
| Small map, top right | click: send the selected robots there; right click: move the camera there |
| End a won or lost mission | `Enter` |
| Win or lose at once, as in the original | `Shift`+`W`+`N`, `Shift`+`L`+`S` |

Resting the pointer on a robot names its weapon and legs. Tip lines at the bottom say what to do next.

### Modern controls

The table above is that of the original. A second set of mouse and keys can be switched on in the launcher (page Controls), behind `F10` (tab Controls) or with `modern_controls = 1` in `roborumble.ini`. `F1` then lists it in the mission. What it does not name stays as above.

| In a mission | Modern controls |
|---|---|
| Scroll | `W`, `A`, `S`, `D`, the arrow keys or the edge of the screen |
| Zoom | mouse wheel |
| Turn and tilt the view | drag with the middle button |
| Select | left button: click or pull a frame; `Ctrl` and click adds one; empty ground deselects |
| Walk, attack | right button on the ground or on an enemy |
| Attack-move | `Q`, then a left click: the selected robots go there and fight whatever comes into reach on the way |
| Keep a group, select it | `Ctrl` and `1` to `6`, then `1` to `6` |
| Small map, top right | left click: move the camera there; right click: send the selected robots there |
| Screenshot | `F12` (`D` moves the view in this set) |

| `roborumble.ini` | Default |
|---|---|
| `modern_controls` | `0`, the controls of the original |
| `key_up`, `key_left`, `key_down`, `key_right` | `W`, `A`, `S`, `D` |
| `key_attack_move` | `Q` |
| `key_screenshot` | `F12` |

A key is `A` to `Z`, `0` to `9` or `F1` to `F12`; anything else counts as the default.

## Settings menu and teleporter

`F10` opens a small menu of its own, in the main menu, in the briefing room and in a mission, which stands still meanwhile. The original has no such menu. The arrow keys or the mouse change a value (the right button steps back), `Page Up` and `Page Down` change the tab (Game, Picture, Sound, Controls and, with cheats on, Cheats with the teleporter), `Esc` or `F10` close it. It does not open over the films, the credits or the sliding doors. Another F key can be chosen there or in the launcher (`menu_key` in `roborumble.ini`, `F10` by default). Side, films and renderer count from the next start, the window and the volumes at once.

### Performance display

`Ctrl+F11` shows frames per second in a corner of the window, again for more (median frame time, worst 1 %, a curve of the frame times), a third time to switch it off. It is off by default and also in the launcher and behind `F10` (tab Picture). It is drawn over the window only: the pictures of the screenshot key and of `-shot` do not contain it.

| `roborumble.ini` | |
|---|---|
| `performance_display` | `off` (default), `small` or `detailed` |
| `performance_corner` | `top_right` (default), `top_left`, `bottom_right` or `bottom_left` |

### Music and sound

The music is that of the CD, as Ogg Vorbis files: `MUSIC/Track02.ogg` to `Track09.ogg` in the game folder or in its `DATA`. GOG's version brings them. From a CD you can copy the audio tracks into files of these names. Without them the game runs without music and says so in `roborumble.log`.

| `roborumble.ini` | |
|---|---|
| `music_volume` | 0 to 100, 30 as in the original |
| `sfx_volume` | 0 to 100, 95 as in the original |
| `reverse_stereo` | `1`: what lies on the right of the picture is heard on the right. The original has the sides swapped, and so has `0` |

All three are in the launcher and behind `F10` too. The original has no recorded voices, its characters talk in text only.

With "Cheats" turned on (launcher, page Game, or `cheats = 1` in `roborumble.ini`) the menu has a tab for it. "Mission or map" names every map of your game data, "Go there" takes you into it:

- Red Star 1 to 16 are played as usual. Winning leads on to the briefing of the next one.
- Terraflux 1 to 7 have their mission rules and opponents. Winning mission 7 takes you to the briefing for mission 8.
- Terraflux 8 to 16 load without their mission rules or opponents. You can also use the teleporter to look around the other maps. Press `F10` to leave.

"What you have" chooses the account and what the professor has sold: as you carry it now, as in a new game, or everything. A jump saves nothing: your saved games stay as they are unless you save over them yourself.

## Saves

A victory brings the report of your advisor, pays the bonuses into your account and lets you save the campaign. The saved games are the engine's own files, `rr-save1.txt` to `rr-save9.txt` next to the program (or in your user folder, see above). Those of the original are not read.

## Command line

| Switch | Effect |
|---|---|
| `-data <folder>` | game folder, if the program is somewhere else |
| `-renderer d3d9\|opengl\|gdi\|auto` | default: `renderer` of `roborumble.ini`, else `auto`: the graphics card (Direct3D 9 on Windows, OpenGL on macOS and Linux), software (`gdi`) if that fails |
| `-shot <file.png>` | write one frame to a PNG and quit, window hidden |
| `-quit <frames>` | quit after that many frames, window hidden |
| `-background` | window off screen, no dialogs; films run as in the original, every start is a first one and `roborumble.ini` is not read |
| `-mode windowed\|borderless` | instead of `window` of `roborumble.ini` |
| `-res <width>x<height>\|auto` | instead of `width` and `height` of `roborumble.ini` |
| `-borders blur\|black` | instead of `borders` of `roborumble.ini` |
| `-ini <file>` | read and write the settings in this file, in the background too |
| `-skipintro` | no logos and intro films |
| `-showcase-record <file.mp4>` | the autopilot plays the Red Star campaign and the program writes it as a video, unseen |
| `-showcase-speed <n>` | how much faster that video runs than the game, 1 (default) or more |
| `-showcase-nomusic` | no background music in that video |

## Recording the autopilot

`roborumble -showcase-record run.mp4` plays all 16 missions with the autopilot of the tests, mouse and keyboard only, and ends by itself. A lost try of a mission is not in the video: each try is played unseen first, and the winning one once more for the picture; the log names both, with their place in the video. No window shows and no sound plays. It draws with the graphics card unless `-renderer gdi` asks for software, which is several times slower. The video is 1920x1080 at 60 pictures a second, with the current step at the top right. The game's 4:3 picture sits in the middle, as the engine has no wider view. It needs `ffmpeg` in the `PATH`.

The whole run is several hours of game time, lost tries included, so give it `-showcase-speed`. The films of the campaign carry their music in their sound: with `-showcase-nomusic` they run silently, their subtitles stay. `-quit <n>` ends the video after `n` pictures. The saved games of the run lie beside the video and are removed at the end; yours are not touched.

## When something goes wrong

`roborumble.log` (next to the program, or in your user folder, see above) starts with the version, the system and the game folder, and names the step before an error. A [report](https://github.com/maluramichael/re-roborumble/issues/new/choose) with that file helps.

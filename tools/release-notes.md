> [!WARNING]
> **Brand new and barely tested.** We are pushing hard to get this playable, so expect bugs, crashes and things that feel wrong.
>
> **How far can you play?** Probably the whole Red Star campaign, all 16 missions. The Terraflux campaign and multiplayer are missing.
>
> **Testers and helpers wanted.** Do you remember how Robo Rumble played? Play a mission next to the original and tell us what is off: speeds, health and damage, the enemies, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-roborumble/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-roborumble).

re-roborumble 0.1.0 is a new engine for Robo Rumble (1998), written from scratch in C++. You need your own copy of the game (CD, installed or GOG), no game data is included.

## First release

**Play**
- The Red Star campaign: 16 missions with their computer opponents, films and credits.
- The original's rules for damage, range, reload times, prices and production times.
- Your own robots, boosters, alien bonuses, the professor's shop and the slot machine, saves between missions.

**Extras**
- A launcher with a control for every setting. No admin rights needed.
- Direct3D 9 or a software renderer, full screen at your resolution (`Alt+Enter`), modern controls as an option.
- Made for Windows XP and later, including 64 bit Windows 10 and 11.

## Systems, editions and help

- Linux and Steam Deck (x86_64): `re-roborumble-linux-x86_64.tar.gz`. Unpack it into a folder you may write to, start `./re-roborumble-launcher`, choose the folder of your copy of the game and press Play. No Wine or Proton (Steam Deck: Desktop Mode). Needs glibc 2.28 or newer, SDL is built in. Not yet played on a desktop or a Deck.
- macOS: no download in this release, [build from source](https://github.com/maluramichael/re-roborumble/blob/master/docs/macos.md).
- Editions: developed and tested with the German CD release. The German GOG version 1.08 holds the same data apart from one setting and comes without films. English, Polish and other editions have not been tried.
- The log is `roborumble.log` beside the program, in the launcher the button "Open the log". In a folder that cannot be written, settings, saved games and the log are in your user folder instead. When the game ends right after Play, the launcher says where the log is.
- Something is off? [Open an issue](https://github.com/maluramichael/re-roborumble/issues/new/choose) and attach the log.

## Not there yet

The Terraflux campaign, multiplayer and the map editor.

## Install on Windows

Run `re-roborumble-setup.exe`, choose the folder of your copy of the game and press Install: for you only, no administrator rights. Uninstalling keeps your saved games and settings. Or take the portable version below.

The files are not signed, so Windows SmartScreen may warn: "More info", then "Run anyway".

## Portable

Extract `re-roborumble-0.1.0-portable.zip` anywhere you can write to. Start `re-roborumble-launcher.exe`, choose the folder of your copy of the game there and press Play.

All the classics we are rebuilding are on [games.devnetik.de](https://games.devnetik.de).

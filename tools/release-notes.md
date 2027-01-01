> [!WARNING]
> **This is an early release.** Expect bugs, crashes and things that feel wrong. We are still checking how closely the engine matches the original.
>
> **How far can you play?** All 16 Red Star missions and the first seven Terraflux campaign missions. Winning Terraflux 7 opens the briefing for mission 8. Storm Drain is playable separately from the launcher.
>
> **Testers and helpers wanted.** Do you remember how Robo Rumble played? Play a mission next to the original and tell us what is off: speeds, health and damage, the enemies, or the texts and speech in your language. You need your copy of the game, no code. [How to help with testing](https://github.com/maluramichael/re-roborumble/blob/master/docs/testing.md), or come and say hi on [Discord](https://malura.de/go/discord?ref=re-roborumble).

re-roborumble 0.2.0 is a new engine for Robo Rumble (1998), written from scratch in C++. Bring your own copy of the game.

## New since 0.1.0

- Choose **Terraflux** when you start a new campaign. The first seven missions have their own objectives and opponents. Build robots with Terraflux parts, buy upgrades from the professor and see how you did in the debriefing after each mission.
- Select **Play Storm Drain** in the launcher to fight through flooded tunnels and destroy the pumping station and its guards.
- Missions load faster because the engine generates smaller textures more quickly.

## Systems, editions and help

- Windows XP and later, including 64-bit Windows 10 and 11. The programs are 32-bit.
- Linux and Steam Deck (x86_64): unpack `re-roborumble-linux-x86_64.tar.gz` into a writable folder, start `./re-roborumble-launcher`, choose your game folder and press Play. On Steam Deck, use Desktop Mode. Requires glibc 2.28 or newer and includes SDL.
- macOS: no download in this release, [build from source](https://github.com/maluramichael/re-roborumble/blob/master/docs/macos.md).
- Editions: developed and tested with the German CD release. The German GOG version 1.08 has the same data apart from one setting and comes without films. English, Polish and other editions have not been tried.
- The log is `roborumble.log` beside the program, in the launcher the button "Open the log". In a folder that cannot be written, settings, saved games and the log are in your user folder instead. When the game ends right after Play, the launcher says where the log is.
- Something is off? [Open an issue](https://github.com/maluramichael/re-roborumble/issues/new/choose) and attach the log.

## Not there yet

The rules and opponents for Terraflux missions 8 to 16, multiplayer and the map editor.

## Install on Windows

Run `re-roborumble-setup.exe`, choose the folder of your copy of the game and press Install: for you only, no administrator rights. Uninstalling keeps your saved games and settings. Or take the portable version below.

The files are not signed, so Windows SmartScreen may show a warning. Choose "More info", then "Run anyway" if you trust the download.

## Portable

Extract `re-roborumble-0.2.0-portable.zip` anywhere you can write to. Start `re-roborumble-launcher.exe`, choose the folder of your copy of the game there and press Play.

All the classics we write fan engines for are on [games.devnetik.de](https://games.devnetik.de).

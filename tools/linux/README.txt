re-roborumble for Linux (x86_64)

A new engine for Robo Rumble (1998). It brings no game files: you need the folder
of your own copy of the game (CD, installed or GOG). The game's files are only read.

1. Unpack the archive to a folder you may write to, for example ~/Games/re-roborumble.
   Settings, save games and logs are kept there, beside the programs.
2. Copy the folder of your installed game to this computer, or use the one that
   Wine, Lutris or Steam's Proton made.
3. Start ./re-roborumble-launcher, choose that folder and press Play.

Without the launcher:  ./roborumble -data ~/Games/roborumble

Steam Deck: unpack in Desktop Mode and start the launcher there, without Proton.
It can be added to Steam as a non-Steam game. Not tried on a Deck yet.

Needed: a 64-bit system with glibc 2.28 or newer (Debian 10, Ubuntu 20.04,
Fedora 29, SteamOS 3 or later), X11 or Wayland and a graphics driver with
OpenGL 3.3 (without it the game draws in software). SDL2 is built into the
programs. The button that opens a folder dialog uses zenity or kdialog; without
them type or paste the path.

An update: unpack the new archive over the old folder. Your settings and save
games stay.

Manual, source and bug reports: https://github.com/maluramichael/re-roborumble
Licences: LICENSE, NOTICE, THIRD_PARTY.md, SDL2-LICENSE.txt and OFL-Archivo.txt

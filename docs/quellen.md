# Robo Rumble (1998): Quellen

Stand 18.12.2026. Urteil: **nutzbar** = Lizenz erlaubt Übernahme (mit Lizenztext), **nur lesen** = keine oder unklare Lizenz, nur Fakten entnehmen, **nicht nutzen** = rechtlich zweifelhaft.

## Ergebnis vorweg

Keine Nachimplementierung, Decompilation, Quellcodefreigabe und kein eigenständiger Entpacker für Robo Rumble gefunden. Der einzige technische Fund ist der Patch RoboRumbleAP.

## Robo Rumble direkt

| Quelle | URL | Lizenz | Was sie liefert | Urteil |
|---|---|---|---|---|
| RoboRumbleAP, C und Python | https://github.com/Crownmuri/RoboRumbleAP | MIT (auf GitHub geprüft) | Proxy-winmm.dll mit Fenstermodus, OGG-Musik, Maus, `DATA\override\`, Dev-Fenster; PAK-Leser (`patch/src/vfs.c`); Laufzeitstrukturen; Teiletabelle je Mission und versteckte Regeln (`apworld/`) | nutzbar |
| Better Zoom and Bug Fixes (Juli 2025) | https://www.moddb.com/mods/better-zoom-and-bug-fixes , Ankündigung: https://steamcommunity.com/app/420970/discussions/0/592903200890208046/ | keine Angabe gefunden | freier Zoom, macht Terraflux 12 lösbar, verhindert Disrupter-Feuer außer Reichweite (Angaben nur aus Suchergebnis, ModDB antwortet mit 403) | nur lesen |
| DxWnd-Profil "RoboRumble (sw)" | https://github.com/DxWnd/DxWnd.reloaded/blob/master/build/exports/RoboRumble%20(sw).dxw | keine Lizenz im Repo erkannt | Fensterprofil; zeigt Registry-Schlüssel `HKLM\SOFTWARE\Metropolis\RoboRumble`, Wert `Directory` | nur lesen |
| PCGamingWiki | https://www.pcgamingwiki.com/wiki/RoBoRumble | Wiki-Lizenz nicht geprüft | Stub: Direct3D 5, Glide 2, Software-Renderer, Mac-Fassung über Wineskin | nur lesen |
| Handbuch (deutsch, Scan) | https://archive.org/details/robo-rumble , https://www.old-games.ru/game/1439.html | © 1998 TopWare | Teile, Booster, Regeln, Steuerung, Credits | nur lesen |
| Demo-Readme (23.01.1998) | https://discmaster.textfiles.com/view/2850/Software%20of%20the%20Month%20Club%201998%20July.iso/pc/GAMES/3Dfx/RRUMBLE/Readme.txt | keine Angabe | Renderer, Tasten, bekannte Fehler | nur lesen |
| Russisches Sprachpaket (Steam-Guide) | https://steamcommunity.com/sharedfiles/filedetails/?id=826609292 | aus der russischen Verkaufsfassung entnommen | Texte und Sprache | nicht nutzen |

## Lösungen und Spielinfos

| Kürzel | Quelle | URL | Hinweis |
|---|---|---|---|
| M | "RoboRumble Walkthrough" im Steam-Forum (2016, Stand 2020) | https://steamcommunity.com/sharedfiles/filedetails/?id=779093375 | beste Quelle: alle 31 Missionen, Preise, Rekorde |
| I | Igromania (russisch) | https://www.igromania.ru/article/507/Rukovodstvo_i_prohozhdenie_po_'Roborumble'.html | unabhängige Zweitquelle, beide Kampagnen |
| | Cheat Shift+W+N | https://www.cheatbook.de/files/roborumble.htm | Mission sofort gewinnen |
| | ChapterCheats, Alien-Mission | https://www.chaptercheats.com/qna/pc/1942/robo-rumble-answers/25765 | Einzelfrage, nicht ausgewertet |
| | Polnische Fanseite | http://www.fajnegry.krakow.pl/r/reflux.htm | nur Kurzvorstellung, keine solucja |
| | Sybex-Lösungsbuch (im Handbuch beworben) | kein Online-Volltext gefunden | |

## Läden, Versionen, Community

| Quelle | URL | Fakt |
|---|---|---|
| Steam 420970 | https://store.steampowered.com/app/420970/ | Steam seit 10.12.2015, Windows und Mac, Deutsch und Englisch |
| GOG 1947156754 | https://www.gog.com/game/robo_rumble | Fassung "1.08 hotfix", de/en/pl, seit 2017 |
| Entwickler zu Zoom | https://steamcommunity.com/app/420970/discussions/0/487876568221806630/ | TopWare: Zoomgrenzen in `adjust.ini` (min/max zoom, etwa Zeile 1280) |
| Mac-Hinweis | https://steamcommunity.com/app/420970/discussions/0/141136086916784550/ | Mac nutzt Software-Renderer |

## Andere Metropolis-Spiele

Keine gemeinsame Engine belegt. Codesuche in den Gorky-17-Projekten nach `VFSD`, `adjust.ini` und `RoboRumble` blieb leer.

| Projekt | URL | Lizenz | Nutzen für uns |
|---|---|---|---|
| OpenGorky (Zig, SDL3) | https://github.com/m1ome/opengorky | MIT | gering: andere Formate; ähnliche Stellgrößen-Datei `adjust.kdt` (Verwandtschaft **vermutet**) |
| Gorky17-Redacted (Rust) | https://github.com/doanamo/Gorky17-Redacted | MIT | gering: Vorgehen mit Ghidra, ähnliches Konsolenkonzept (**vermutet**) |
| Gorky-17-18-web-port | https://github.com/Carter54git/Gorky-17-18-web-port | MIT | keiner |
| gorky17-3dgfx-exporter | https://github.com/Guain-Daughauis/gorky17-3dgfx-exporter | MIT | keiner belegt |
| lgp-gorky17 | https://github.com/Fun4Tux/lgp-gorky17 | keine | keiner |
| pc-teenagent-doc | https://github.com/vs-sr-dev/pc-teenagent-doc | keine | keiner (2D, DOS, `.RES`) |
| Katharsis | keine Formatdoku gefunden | | |

## Durchsucht ohne Treffer

recomp.fyi (https://recomp.fyi/data/projects.json), osgameclones (https://github.com/opengaming/osgameclones, `games/r.yaml`), GitHub (Repos und Code), Websuche nach XeNTaX, ZenHAX, ResHax, QuickBMS und `VFSD`, GameFAQs.

Nicht aufgerufen: tcrf.net, web.archive.org.

## Bilder im Repo

Jedes Bild unter `launcher/art/` und `docs/` steht hier mit seiner Herkunft, `tests/test_reports.cpp` prüft das.

**Eigene Kompositionen dieses Projekts**, von Hand aus der Grafik des Spiels zusammengesetzt, nichts gezeichnet oder generiert; die Rohgrafik bleibt in `.local/`:

- `launcher/art/title.png`, `launcher/art/lettering.png`, `launcher/art/spine.png`: Titelbild, Schriftzug und Rücken des Launchers
- `launcher/art/icon.png`: aus `app/roborumble.ico` erzeugt (`launcher/art/render.py`)
- `docs/images/banner.jpg`: Kopfbild der README

**Bilder unserer Engine** aus den Daten der deutschen Fassung, teils für das Bild gestellt (`tools/shots.py`, Liste in `docs/images/shots.txt`, `tests/test_gallery.cpp`):

- `docs/images/battle.jpg`, `docs/images/army.jpg`, `docs/images/build.jpg`, `docs/images/crossfire.jpg`, `docs/images/water.jpg`, `docs/images/menu.jpg`
- `docs/images/launcher.png`: Bild unseres Launchers

**Erzeugt** von `tools/progress.py`: `docs/progress.svg`, `docs/progress-dark.svg`.

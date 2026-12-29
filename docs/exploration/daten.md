# Fassungen, Exe, Datenformate und Werkzeuge

Part of [exploration.md](../exploration.md).

## Vorhandene Nachbauten

Gesucht am 18.12.2026 (Websuche, recomp.fyi): keine Decompilierung, Recompilierung oder eigene Engine gefunden. Alle Funde mit Lizenz: [quellen.md](../quellen.md).

Ein Fund hilft trotzdem: [RoboRumbleAP](https://github.com/Crownmuri/RoboRumbleAP) (MIT, gelesen auf Stand 145fcb1) ist ein Patch für das Original (Proxy-`winmm.dll`: Fenstermodus, CD-Musik aus OGG, Maus, Datei-Overrides) samt Missionswissen für Archipelago. Nutzbar als Wissensquelle für:

- den Fensterweg des Software-Renderers (`patch/src/ddwin.c`), interessant für das Orakel;
- das Öffnen von Dateien im Original: Funktion `0x4EF634` in `rr_soft.exe` (`patch/src/vfs.c`), Archive gehen vor losen Dateien;
- die Tabelle, welche Teile eine Mission erlaubt: `0x52F4F0` (`apworld/roborumble/data.py`, hier nicht nachgeprüft);
- versteckte Missionsregeln, etwa Red Star 1: verloren bei 3 zerstörten eigenen Robos (`apworld/roborumble/logic.txt`, hier nicht nachgeprüft).

Übernommener Code: keiner. Wird welcher übernommen, gehört der Lizenztext nach `THIRD_PARTY.md`.

## Fassungen

Verglichen wurden die CD-Installation und die GOG-Fassung 1.08 (deutsch).

- 15 der 16 PAK-Archive sind bytegleich. `INI.PAK` unterscheidet sich nur in einem Schlüssel von `adjust.ini` (`basic_level_size`).
- Die drei Exes sind gleich groß und unterscheiden sich in 5 Bytes (`rr_soft`, `rr_dx5`) bzw. 12 Bytes (`rr_glide`).
- Die neun Videos sind gleich groß.
- GOG legt die CD-Musik als `MUSIC/Track02.ogg` bis `Track09.ogg` bei.

**Folge:** Die Engine liest beide Installationen. Referenz für Adressen ist die GOG-Fassung von `rr_soft.exe`.

## Exe

| | `rr_soft.exe` (GOG) |
|---|---|
| Größe, `.text` | 1.520.128 Bytes, 1.213.440 Bytes |
| Linker, Zeitstempel | 3.0, 25.05.1998 |
| Importe | DDRAW, DSOUND, WINMM, WSOCK32, AVIFIL32, MSVFW32, KERNEL32, USER32, ole32 |
| Varianten | `rr_dx5.exe` (DirectDraw/Direct3D), `rr_glide.exe` (Glide) |

- **Ghidra-Projekt** (ROB-5664): eigenes privates Repo `re-roborumble-ghidra` neben diesem, mit der GOG-Fassung von `rr_soft.exe`. Die Adressen dieser Datei stehen dort mit Namen und Kommentaren (`uv run tools/ghidra.py find Robot::hurtByShot`). Die Namen sind eigene, die Exe liefert keine.
- Die Runtime-Meldung nennt Microsoft Visual C++. Die zusätzlichen Abschnitte `.data1`, `DATA`, `CONST`, `_data` stammen **vermutlich** aus Objektdateien eines anderen Übersetzers oder Assemblers.
- Die Exe enthält 88 Namen von Quelldateien (Assert-Texte). Sie zeigen den Aufbau: eigene 3D-Engine (`bbengine.cpp`), Dateisystem (`cvfs.cpp`), Ton (`fmod.c`), Wegfindung (`npath.cpp`), Roboter (`robot.cpp`, `head.cpp`, `legs.h`), Waffen (`laser.cpp`, `buzzer.cpp`, `nuke.cpp` und weitere), Basis (`mainbase.cpp`), Spielautomat (`bandit.cpp`), Editor (`editor.cpp`), Netz (`mplayer.cpp`, `winsock.cpp`).
- **Die Missions-KI ist fest einprogrammiert**, nicht in den Daten: `ai_a2`, `a3`, `a5`, `a8`, `a9`, `a10`, `a11`, `a13`, `a14`, `a15`, `ai_alien`, `ai_b2`, `b4`, `b5`, `b7`, `b9`, `b10`, `b12`, `b15` (je `.cpp`), dazu `ai.cpp` und `strategy.cpp`. Jede dieser Missionen braucht Arbeit an der Exe.

## Datenformate

### PAK (belegt, `tools/pak.py`)

`"VFSD"`, u32 Anzahl, je Eintrag u8 Namenslänge, Name, u32 Größe, Daten; am Ende `"DSFV"`. Unkomprimiert. 16 Archive, 2108 Einträge, alle restlos gelesen. `RRPAK.LST` nennt die Ladereihenfolge.

### Modelle und Animationen (belegt, `tools/formats.py`)

| Format | Aufbau | Geprüft |
|---|---|---|
| `.msh` binär | `"BMSH"`, u16 Materialzahl, je Material Name und Textur (u8-Länge), dann Blöcke: u32 Art, u32 absolutes Ende, u8-Länge und Name, Inhalt | 164 Dateien, 1889 Objekte |
| Art 1 | u32 Vertexzahl, je 5 float (x y z u v), u32 Flächenzahl, je 16 Bytes: 3 u16 Indizes, u16 (immer 0), u32 Glättungsgruppen, u32 Materialindex | Indizes im Bereich; bei 2 Flächen von `lighthan.msh` liegt das Material hinter der Liste |
| Art 2, Art 3 | 3x3-Matrix bzw. ein Punkt (3 float); Bedeutung **vermutet** Objektachsen und Drehpunkt | Länge stimmt überall |
| `.msh` Text | `Mesh:`, `Vertices:` (`X: Y: Z: U: V: nX: nY: nZ:`), `Faces:` (`A: B: C: ... Smoothing: Material:`), `Matrix:`, `Translation:`; auch `OmniLight` und `SpotLight` (nicht gelesen). Die Textur je Material steht in der `.txt` daneben (`Material,Textur`), auch bei binären Modellen (siehe unten) | 80 Dateien (`engine/assets/mesh.cpp`, Testfall `mesh_reads_all_models`); `elements/redstill.msh` ist leer |
| `.msa` | `"BMSA"`, u32 Bilder, u32 Objekte, Namen, dann Bilder mal Objekte Sätze: u16 Objektindex und 3x4-Matrix | 157 Dateien |

**Textur und v eines Modells** (`rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen, ROB-5436, umgesetzt in `engine/assets/mesh.cpp`):

- **v zählt von unten.** Der Lader der Ecken (`0x407d24`, für binäre und Textmodelle derselbe) speichert `1 - v` (Konstante `0xe48b18` = 1,0). Ohne das lag jede Modelltextur gespiegelt: an den MG-Läufen (`UCHWYDZ`, unten schwarz) fehlten die dunklen Enden.
- **Die `.txt` nennt die Textur**, nicht der Kopf der `.msh` (`0x407450`, „Adding material names from %s“). `robots/laser.msh` nennt für `LASDZIA` die gleichnamige orange Textur, `laser.txt` die violette `REDBRON`, und so zeichnet sie das Original. Namen mit `ANI` stehen für Bildfolgen, `ice_texture` ist eine vom Spiel erzeugte Textur, dort bleibt die Engine beim Kopf.
- **Eine Tabelle für alle Modelle** (ROB-5499, belegt aus dem Code): `0x407450` trägt jeden Materialnamen einmal ein (Vergleich mit Groß- und Kleinschreibung, Zähler `0x937440`, wird nie geleert), der erste Eintrag gewinnt samt seinem Ordner (`txt/` oder `elemtxt/`). Der Lader der Ecken (`0x407d24`) sucht die Textur eines Dreiecks nur in dieser Tabelle. Geladen wird einmal beim Programmstart (`0x4abf74`): die Hindernisklassen in der Reihenfolge von `obstcls.dat` (`0x4583d0`, bei animierten erst das bewegte, dann das stehende Modell), Köpfe und Beine aus `reflux.ini` (`0x443c80`), dann die Effekte (`0x477950`, `0x40df00`, `0x41fae0`), zuletzt `lev_01` und `effect/taran`. `material_table` in `engine/assets/mesh.cpp` baut dieselbe Tabelle. Sichtbar anders wurden vor allem `MAT0` (jetzt `REMIE3` von `con_arm`, bisher teils weiß, weil keine Textur genannt war), die Rohre (`MAT1` ist `MET2`), `spot3` und `spot4` (`00` ist `SPOT`), der Kopf der zielsuchenden Rakete (`0NITY` ist `NITY` vom Raketenwerfer) und der Eraser (`0WEAPON` ist `REDBRON`). `NUKE` und `Nblu` findet das Original wegen Leerzeichen im Namen nicht, dort bleibt die Engine beim Kopf der `.msh`.
- **Wirkung** (abweichende Pixel im ganzen Bild samt Anzeige, mehr als eine RGB565-Stufe, vorher und nachher): `07-a1-moved` 7,8 und 6,0 %, `08-a1-turned` 7,5 und 4,5 %, `09-a1-zoomed` 7,5 und 4,7 %, `robots-walked` 17,5 und 13,2 %, `build-07-open` 1,8 und 1,5 %. Die Briefing-Bilder sind gleich oder näher. Bildzähler sind dabei nicht angeglichen (Strudel), mit den Zahlen unter „Missionsansicht“ sind diese Werte nicht vergleichbar.

`elements/metal.msa` passt nicht (Kopf nennt 100 Bilder, die Datei ist zu kurz) und steht als erwartete Ausnahme in `tools/formats.py`.

### Karten (`maps/<name>/`, 44 Karten)

| Datei | Inhalt | Stand |
|---|---|---|
| `.bf` | u32 Breite, u32 Höhe, je Zelle 9 Bytes, zeilenweise | belegt |
| `.bf` Bytes 0 und 1 | Index der Bodentextur in `.dct` | belegt (Bild unten) |
| `.bf` Byte 6 | Höhenstufe der Gitterecke links oben der Zelle, 0 bis 4, je Stufe 75 nach unten | belegt (Probekarte) |
| `.bf` Bytes 2 und 3 | zweite Texturlage, `0xFFFF` ohne; in allen Karten nur `WATER1`, `ACID1` oder `ICE` | belegt |
| `.bf` Bytes 7 und 8 | Verschiebung der Gitterecke in x und y (Abschnitt „Licht, Schatten und Texturstufen“ (`grafik.md`)) | belegt |
| `.bf` Bytes 4 und 5 | Lage der Bodentextur und der zweiten Lage in der Zelle: Vierteldrehungen 0 bis 3, +4 u gespiegelt, +8 v gespiegelt | belegt (Exe und Vergleich) |
| `.dct` | 138 Texturnamen aus `bkg/` | belegt |
| `.map` | je Zeile `Objekt,x,y,Drehung,Schalter` in Zellen; alle 13490 Namen stehen in `obstcls.dat`, Drehung 0 bis 3 in Vierteln (einmal 4), die letzte Zahl setzt das Objekt je Stufe um 75 tiefer | belegt |
| `.ir` | Anzahl, dann je Zeile sechs Zahlen, **vermutet** `x y Spieler Waffe Beine Extra` (die Anzahl stimmt in allen 44 Karten): Startroboter. In Mission A1 neunmal Waffe 8 (Laser), passend zur Missionsbeschreibung | vermutet |
| `.trg` | Auslöser als Text: `pos:(x,y) obst_pos:(x,y) type: n name: gateani\|switch` | belegt |
| `.lts` | Lichter als Text: Ort, Farbe, Stärke, Reichweite | belegt |
| `.ini` | Schatten, Umgebungslicht, Nebel | belegt |
| `.flp` | 2048 Bytes, ein Bit je Zelle eines 128x128-Rasters: gesetzt teilt von rechts oben nach links unten statt von links oben nach rechts unten | belegt (Exe und Vergleich) |
| `.lgd` | 560 Bytes, vier Sätze zu 0x8c Bytes: die Hauptbasen (Abschnitt „Missionsansicht“ (`grafik.md`)) | Zustand, Ort und Ringzahl belegt, Rest nicht gelesen |
| `.shd` | 256x256 Bytes, nur die Werte 255 und 80; es gibt zwei, `a-03` und `b-09`, mit gleichem Inhalt. Keine Exe (CD und GOG) nennt die Endung | unbenutzt (belegt an den Exe-Dateien), **vermutet** ein liegengebliebener Stand der Schattenmaske |

Alle 44 Karten samt Modellen und Texturen ihrer Hindernisse liest die Engine (Testfall `map_reads_all_maps`). `maps/a-10/a-09/` ist eine versehentlich mitgelieferte Kopie, keine Karte. Dem Modell des Bodenschalters fehlt die Textur `elemtxt/switch.3df`.

`tools/render_map.py` zeichnet eine Karte von oben aus `.bf`, `.dct`, den Texturen und `.map`. Bei `a-01` passen Gräben, Pfeile und die Objektreihen an den Grabenrändern zusammen. Das Spiel spiegelt die y-Achse nicht (Orakel).

### Hindernisse

- `obstcls.dat`: `Klasse,Modell,Breite,Tiefe[,Standbild]`.
- `elements/<name>.m`: Grundfläche als Raster (`X`, `H`, `.`), zweite Lage nach `-`.
- `obstcls.ini`: Lage, Maßstab, Licht und Ton je animiertem Objekt. Das ruhende Bild braucht davon nur `lightMult`, den Rest braucht der bewegliche Teil (`grafik.md`, „Bewegung“).

So stehen die Modelle auf der Karte (umgesetzt in `engine/game/preview.cpp`; Maßstab und Drehung aus der GOG-Exe gelesen, `0x45b500` und `0x45da20`, und an Probekarten im Orakel geprüft):

- **Maßstab:** Bei Klassen mit Breite und Tiefe wird der Teil des Modells, der auf dem Boden steht (Ecken mit |z| < 2), auf Breite x 200 und Tiefe x 200 gestreckt und in die Ecke der Zelle geschoben; z mit dem größeren der beiden Faktoren. Bei `0,0` bleibt das Modell, wie es ist, die Größe in Zellen kommt aus seinen Teilen mit `box` im Namen. Diese Teile werden nie gezeichnet.
- **Drehung:** in Vierteln um den Modellursprung (x' = -y, y' = x), dann zurückgeschoben um (Tiefe, 0), (1, Tiefe) oder (0, 1) Zellen. Nach halber und Dreivierteldrehung ist es nur eine Zelle statt der Modellgröße, so macht es das Original. Auch die belegten Zellen liegen dann links (Drehung 2) bzw. oberhalb (Drehung 3) der Kartenzelle (`0x45e7e0`, Zellen am Orakel mit `peek` gelesen, umgesetzt in `engine/game/grid.cpp`).
- **Höhe:** nur die letzte Zahl der `.map`-Zeile, nicht der Boden darunter.
- **Animierte Klassen** (mit Standbild): die Vorschau zeigt das Standbild. Das bewegliche Modell kommt im ersten Bild seiner `.msa` dazu, bei den Toren wie bei allen anderen (`v' = (v - Drehpunkt) * M + t`, Lage wie in „Bewegung“). In der Mission bewegt es sich mit dem Zustand des Tors (`missionen.md`, „Tore und Bodenschalter“). `lightMult` gilt nur für das bewegliche Modell, das Standbild daneben bekommt 1 (**vermutet**, am Orakel an den Torrahmen von Mission 4 gesehen, in der Exe nicht nachgelesen). Geschütze sind eingefahren, bei `spot*` ist es der Scheinwerfer selbst, den das Original nicht zeichnet (`grafik.md`, „Scheinwerfer“). In der Mission bewegt er sich (`grafik.md`, „Bewegung“).
- **Verdeckung:** Der Boden verdeckt nie ein Hindernis, auch wenn es in einer Senke oder darunter steht.

### Texturen, Bilder, Ton, Video

- `.3df` (3dfx): Textkopf (`3df v1.1`, Format, Mipstufen, Seitenverhältnis). Meist `yiq`: 16 Y-Werte, 4 I- und 4 Q-Tripel (int16, big endian), dann je Texel ein Byte (4 Bit Y, 2 Bit I, 2 Bit Q), Stufen von groß nach klein (belegt, `tools/render_map.py`). Dazu `i8` und `rgb565` (noch ohne Leser).
- `.tga` (unkomprimiert, 16, 24 oder 32 Bit), `.pcx` (8 Bit, RLE): übliche Formate, alle lesbar (belegt, Testfall `pictures_decode_all`).
- `.fnt` (belegt, `engine/assets/font.cpp`): 256 Sätze zu je sechs `int32` (Index ist der Code in cp1252): links, oben, rechts, unten des Zeichens im gleichnamigen `.pcx` (einschließlich), Vorschub, Grundlinie (Zeile im Bild). Die Hintergrundfarbe des Bildes ist durchsichtig. Das Original zeichnet den Text erst schwarz um ein, zwei und drei Pixel nach rechts unten, dann selbst.
- `.wav`: PCM 16 Bit, 22050 Hz.
- `PAK2/*.avi`: Intel Indeo 5, 15 Bilder je Sekunde, PCM 22050 Hz Stereo. Größen 640x180, dazu 640x320, 480x256, 128x128, 32x32.

### Spielregeln und Abläufe als Text

| Datei | Inhalt |
|---|---|
| `reflux.ini` | alle Teile: 17 Waffen, 17 Beine mit Klasse, Modell, Kosten, Reichweite, Nachladezeit |
| `adjust.ini` | viele Stellgrößen (Ton, Kamera, Alien, Abspann, Testschalter wie `free_camera`, `disable_intro`) |
| `level1.ini` | Zuordnung der Teile je Seite, Produktionszeiten |
| `maps/levels.txt` | Reihenfolge: je Seite 16 Missionen, dann `gameover` |
| `lev-a-N.seq`, `lev-b-N.seq` | Kameras der Mission, siehe „Missionsvorschau“ in `menue-und-start.md` |
| `*.dlg` | Gesprächsskript: Marken, `TALKER`, `YOU`, `SWITCH`, `IF`, `GOTO` und Befehle wie `OPEN_LEVEL_PREVIEW`, `RUNBANDIT`, `LISTBOOSTERS`, `STARTSERVER` |
| `intro.scr`, `*.dsc` | Vorspanntexte und Untertitel zu den Videos |
| `lang.ini` | alle Oberflächentexte, mit Nummern |
| `mpmaps.dat` | Mehrspielerkarten `dm1` bis `dm9`, Größe, Spielerzahl |

Das ganze Menü ist ein Gespräch: Der Roboter `Zuom IV` ist das Hauptmenü, Präsidentenvertreterin, Spion, Berater und Professor führen durch Briefing und Einkauf.

## Werkzeuge

```sh
uv run --no-project python -I tools/pak.py extract <Spielordner>/DATA/DATA/PAK .tmp/pak
uv run --no-project python -I tools/formats.py .tmp/pak
uv run --no-project python -I tools/render_map.py .tmp/pak a-01 .tmp/a-01.png
uv run --no-project python -I tools/test_pak.py
uv run --no-project python -I tools/test_formats.py
```

Die Werkzeuge, die Spieldaten lesen, setzen sich über `tools/guard.py` eine harte Speichergrenze. Entpackte Spieldaten bleiben lokal.

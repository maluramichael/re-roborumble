# Exploration: Robo Rumble (1998, Metropolis Software / TopWare)

Stand 18.12.2026. **Belegt** heißt: mit den Werkzeugen in `tools/` oder direkt an den Dateien geprüft. **Vermutet** steht ausdrücklich dabei.

## Vorhandene Nachbauten

Gesucht am 18.12.2026 (Websuche, recomp.fyi): keine Decompilierung, Recompilierung oder eigene Engine gefunden. Alle Funde mit Lizenz: [quellen.md](quellen.md).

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
| `.msh` Text | `Mesh:`, `Vertices:` (`X: Y: Z: U: V: nX: nY: nZ:`), `Faces:` (`A: B: C: ... Smoothing: Material:`), `Matrix:`, `Translation:`; auch `OmniLight` und `SpotLight` (nicht gelesen). Die Textur je Material steht in der `.txt` daneben (`Material,Textur`) | 80 Dateien (`engine/assets/mesh.cpp`, Testfall `mesh_reads_all_models`); `elements/redstill.msh` ist leer |
| `.msa` | `"BMSA"`, u32 Bilder, u32 Objekte, Namen, dann Bilder mal Objekte Sätze: u16 Objektindex und 3x4-Matrix | 157 Dateien |

`elements/metal.msa` passt nicht (Kopf nennt 100 Bilder, die Datei ist zu kurz) und steht als erwartete Ausnahme in `tools/formats.py`.

### Karten (`maps/<name>/`, 44 Karten)

| Datei | Inhalt | Stand |
|---|---|---|
| `.bf` | u32 Breite, u32 Höhe, je Zelle 9 Bytes, zeilenweise | belegt |
| `.bf` Bytes 0 und 1 | Index der Bodentextur in `.dct` | belegt (Bild unten) |
| `.bf` Byte 6 | Höhenstufe der Gitterecke links oben der Zelle, 0 bis 4, je Stufe 75 nach unten | belegt (Probekarte) |
| `.bf` Bytes 2 und 3 | zweite Texturlage, `0xFFFF` ohne | gelesen, noch nicht gezeichnet |
| `.bf` Bytes 7 und 8 | Verschiebung der Gitterecke in x und y (Abschnitt „Licht, Schatten und Texturstufen“) | belegt |
| `.bf` Bytes 4 und 5 | **vermutet** Begehbarkeit | offen |
| `.dct` | 138 Texturnamen aus `bkg/` | belegt |
| `.map` | je Zeile `Objekt,x,y,Drehung,Schalter` in Zellen; alle 13490 Namen stehen in `obstcls.dat`, Drehung 0 bis 3 in Vierteln (einmal 4), die letzte Zahl setzt das Objekt je Stufe um 75 tiefer | belegt |
| `.ir` | Anzahl, dann je Zeile sechs Zahlen, **vermutet** `x y Spieler Waffe Beine Extra` (die Anzahl stimmt in allen 44 Karten): Startroboter. In Mission A1 neunmal Waffe 8 (Laser), passend zur Missionsbeschreibung | vermutet |
| `.trg` | Auslöser als Text: `pos:(x,y) obst_pos:(x,y) type: n name: gateani\|switch` | belegt |
| `.lts` | Lichter als Text: Ort, Farbe, Stärke, Reichweite | belegt |
| `.ini` | Schatten, Umgebungslicht, Nebel | belegt |
| `.flp` | 2048 Bytes, ein Bit je Zelle eines 128x128-Rasters: andere Diagonale der Bodendreiecke | gelesen, Richtung offen |
| `.lgd`, `.shd` | unbekannt (`.shd` 65536 Bytes, nur 2 Stück) | offen |

Alle 44 Karten samt Modellen und Texturen ihrer Hindernisse liest die Engine (Testfall `map_reads_all_maps`). `maps/a-10/a-09/` ist eine versehentlich mitgelieferte Kopie, keine Karte. Dem Modell des Bodenschalters fehlt die Textur `elemtxt/switch.3df`.

`tools/render_map.py` zeichnet eine Karte von oben aus `.bf`, `.dct`, den Texturen und `.map`. Bei `a-01` passen Gräben, Pfeile und die Objektreihen an den Grabenrändern zusammen. Das Spiel spiegelt die y-Achse nicht (Orakel).

### Hindernisse

- `obstcls.dat`: `Klasse,Modell,Breite,Tiefe[,Standbild]`.
- `elements/<name>.m`: Grundfläche als Raster (`X`, `H`, `.`), zweite Lage nach `-`.
- `obstcls.ini`: Lage, Maßstab, Licht und Ton je animiertem Objekt. Das ruhende Bild braucht davon nur `lightMult`.

So stehen die Modelle auf der Karte (umgesetzt in `engine/game/preview.cpp`; Maßstab und Drehung aus der GOG-Exe gelesen, `0x45b500` und `0x45da20`, und an Probekarten im Orakel geprüft):

- **Maßstab:** Bei Klassen mit Breite und Tiefe wird der Teil des Modells, der auf dem Boden steht (Ecken mit |z| < 2), auf Breite x 200 und Tiefe x 200 gestreckt und in die Ecke der Zelle geschoben; z mit dem größeren der beiden Faktoren. Bei `0,0` bleibt das Modell, wie es ist, die Größe in Zellen kommt aus seinen Teilen mit `box` im Namen. Diese Teile werden nie gezeichnet.
- **Drehung:** in Vierteln um den Modellursprung (x' = -y, y' = x), dann zurückgeschoben um (Tiefe, 0), (1, Tiefe) oder (0, 1) Zellen. Nach halber und Dreivierteldrehung ist es nur eine Zelle statt der Modellgröße, so macht es das Original.
- **Höhe:** nur die letzte Zahl der `.map`-Zeile, nicht der Boden darunter.
- **Animierte Klassen** (mit Standbild): die Vorschau zeigt das Standbild. Nur bei den Toren kommt das bewegliche Modell im ersten Bild seiner `.msa` dazu (`v' = (v - Drehpunkt) * M + t`). Geschütze sind eingefahren, bei `spot*` ist es der Lichtkegel (**vermutet**, dass er zum Licht gehört).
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
| `lev-a-N.seq`, `lev-b-N.seq` | Kameras der Mission, siehe „Missionsvorschau“ unten |
| `*.dlg` | Gesprächsskript: Marken, `TALKER`, `YOU`, `SWITCH`, `IF`, `GOTO` und Befehle wie `OPEN_LEVEL_PREVIEW`, `RUNBANDIT`, `LISTBOOSTERS`, `STARTSERVER` |
| `intro.scr`, `*.dsc` | Vorspanntexte und Untertitel zu den Videos |
| `lang.ini` | alle Oberflächentexte, mit Nummern |
| `mpmaps.dat` | Mehrspielerkarten `dm1` bis `dm9`, Größe, Spielerzahl |

Das ganze Menü ist ein Gespräch: Der Roboter `Zuom IV` ist das Hauptmenü, Präsidentenvertreterin, Spion, Berater und Professor führen durch Briefing und Einkauf.

## Hauptmenü (belegt am Bild des Originals)

Alle Maße in Pixeln bei 640x480, umgesetzt in `engine/game/menu.cpp`.

- Hintergrund `briefing/bg.tga`, Anführer `briefing/a/leader.tga` (Terraflux `briefing/b/`) bei (43, 40), sprechende Figur `briefing/a/<figur>.tga` bei (400, 200), Grün ist durchsichtig. Unten fünf Knöpfe (`g_` grau, `s_` gewählt) in der Reihenfolge der Namen 300 bis 304 aus `lang.ini`; um den gewählten ein gelber Rahmen, dessen Helligkeit sinusförmig mit 20 Bildern Periode schwankt.
- Sprechblasen: Verlauf aus `talk_color1..4`, Rahmen `talk_window_frame` (`adjust.ini`), Zipfel 24 lang und 24 hoch. Figuren sprechen rechtsbündig bis x = 421, die Antworten stehen ab x = 230. Zeilenabstand 19 bei Rede, 25 bei Antworten.
- Bei den Antworten zählt nur die Höhe der Maus, nicht ihre x-Position. Tasten (Pfeile, Enter, Esc) haben im Menü des Originals keine Wirkung.
- Name eines Knopfs nach `talker_desc_timeout` (800 ms) an der Mausposition, Schrift `eusml2`.
- Klickton `wav/menu1.wav`: **vermutet** aus den Aufrufstellen in der Exe, nicht gehört (das Orakel läuft stumm).

## Vorspann und Anführerwahl (belegt am Bild des Originals)

Umgesetzt in `engine/game/menu.cpp`.

- Das Programm beginnt mit dem Gespräch des Präsidenten: acht Sätze aus `intro.scr` (`president_text`, `side_a_text`, `side_b_text`, ein `\` am Zeilenende setzt den Satz fort) vor `intro/prestalk.tga`, weiter mit der linken Maustaste. „Neue Kampagne starten“ führt wieder hierher.
- Sprechblasen des Vorspanns: breiteste Zeile + 41 breit, 20 je Zeile + 21 hoch (die des Gesprächs sind 36 und 18). Präsident: linke obere Ecke (190, 260), Zipfel links. Anführer a: rechte obere Ecke (451, 130); Anführer b: rechte untere Ecke (431, 441).
- Danach `intro/cyl.tga` mit „Wählen Sie einen Anführer“ (`lang.ini` 0 bis 2, `bigfont`); unter der Maus der Name der Seite (506 Firepower, 507 Brainpower). Oben Red Star, unten Terraflux. Die genauen Klickflächen des Originals sind nicht gemessen, die Rechtecke in `menu.cpp` sind **vermutet**.
- Terraflux nutzt `briefing/b/` (`leader.tga` hat grünen Hintergrund), die Namen 310 bis 314 und `b-*.dlg`.

## Missionsvorschau (belegt am Bild des Originals)

`lev-a-N.seq`: erste Zeile die Anzahl, dann je Kamera `Blickrichtung Neigung x y z 90`. Die erste Kamera zeigt das Briefing nicht (**vermutet**: Kamera beim Missionsstart). `OPEN_LEVEL_PREVIEW` zeigt die zweite, jedes `ADVANCE_LEVEL_PREVIEW` die nächste. Die Ansichten stehen still, es gibt keine Kamerafahrt. Die sechste Zahl hatte keine sichtbare Wirkung.

- Fenster 180x135 ab (271, 73).
- Winkel in 256stel einer Umdrehung. Neigung 0 blickt senkrecht nach unten, A1 nutzt -35 (49 Grad).
- (x, y) ist der Bodenpunkt in der Fenstermitte, eine Zelle misst 200. Der Abstand des Auges entlang der Blickachse ist -z.
- Brennweite 180 Pixel waagrecht, 168,75 senkrecht.
- Blickrichtung 0: rechts ist +x, unten ist +y. Mit wachsender Blickrichtung dreht sich die Karte im Uhrzeigersinn.
- Texturen liegen mit u nach +x und v nach +y in der Zelle. Außerhalb der Karte ist es schwarz.

Gemessen mit Probekarten in der Kopie des Orakels: in `maps/a-01` die Bodentexturen durch ein Schachbrett ersetzt, `.lts` ohne Lichter, `Ambient=255`, die `.map` mit einzelnen Hindernissen in allen Drehungen. Die Engine liest dieselben Dateien und trifft Zellgrenzen, Kartenrand, Senken und Umrisse.

**Boden:** eine Höhe je Gitterpunkt, z = -75 x Stufe (Byte 6 der Zelle, deren linke obere Ecke der Punkt ist), außerhalb der Karte 0. Jede Zelle sind zwei Dreiecke, geteilt von links oben nach rechts unten.

Vergleich auf der echten A1 und B1 (Prüfpunkte `br-1`, `br-2`, `b-br-1`, `b-br-2`, Stand 2026-12-18), ohne Licht und Schatten, nur im Vorschaufenster:

| Prüfpunkt | abweichende Pixel | nach einem Helligkeitsfaktor je Kanal | nach Faktor je 8x8-Feld | beste Verschiebung |
|---|---|---|---|---|
| `br-1` | 72 % | 21 % (0,44 0,37 0,24) | 11 % | (0, 0) |
| `br-2` | 72 % | 8 % (0,20 0,23 0,05) | 4 % | (0, 0) |
| `b-br-1` | 79 % | 32 % (0,33 0,31 0,21) | 11 % | (0, 0) |
| `b-br-2` | 72 % | 25 % (0,35 0,27 0,09) | 12 % | (0, 0) |

„Abweichend“ heißt mehr als 24 in einem Farbkanal. „Beste Verschiebung“: das Engine-Bild wurde um bis zu 3 Pixel verschoben und der örtliche Kontrast korreliert; ohne Verschiebung passt es überall am besten.

Mit Licht, Schatten und Texturstufen (Abschnitt darunter) weichen am ganzen Bild ab: `br-1` 0,742 %, `br-2` 0,431 %, `b-br-1` 0,979 %, `b-br-2` 0,943 %. Bei `b-br-2` sind die acht Startroboter der `.ir` ausgenommen (ohne die Ausnahme 1,029 %). `b-br-1` liegt knapp unter der Grenze von 1 %.

Offen:

- Startroboter, Basis (Strudel) und Effekte: keine Hindernisse, sie fehlen noch.

## Licht, Schatten und Texturstufen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/light.cpp` und `engine/game/preview.cpp`. Die Adressen nennen die gelesene Stelle. **Belegt** heißt hier: aus der Exe gelesen, und die Vorschau trifft damit die vier Prüfpunkte (unten). Was daran nur gelesen und nicht einzeln gemessen ist, steht unter „Offen“.

**Werte** (`0x40c204`, `.ini` der Karte): `[shadow] lightX/Y/Z` ist die Sonne, `shadow_level` die Helligkeit im Schatten von 255 (ohne Eintrag 20, so bei 2 Karten), `battlefieldAmbient` und `obstacleAmbient` das Grundlicht (ohne Eintrag 40). Die Sonne steht ohne Eintrag bei z = -20000. Aus `adjust.ini`: Licht am Boden höchstens 190, Sonnendämpfung mindestens 0,5.

**Lichter** (`0x416990`, `.lts`): x, y, z, Farbe r g b, Reichweite, Stärke. Die Reichweite ist ein Quadrat des Abstands.

**Boden** (`0x463340`), je Gitterpunkt, ohne Normale und ohne Höhe: Start beim Grundlicht; jedes Licht mit waagrechtem Abstandsquadrat `d2 < Reichweite - z*z` gibt `Farbe * (1 - d2 / (Reichweite - z*z)) * 255 * Stärke` dazu. Höchstens 190, gerundet zur geraden Zahl.

**Gitterpunkte** (`0x462be0`): die Bytes 7 und 8 der Zelle verschieben die Ecke in x und y um 0, -30, -20, -10, 10, 20, 30 oder 0. Liegt die Ecke tiefer (Byte 6 nicht 0), bleibt sie im Raster.

**Hindernisse** (`0x403dc0`, Normalen `0x4084b4`), je Ecke: Flächennormalen werden je Ecke summiert. Start beim Grundlicht; jedes Licht mit räumlichem `d2 < Reichweite` und positivem Kosinus zur Normale gibt `v = 255 * Kosinus * (1 - d2 / Reichweite)` (bei `d2 < 0,09 * Reichweite` immer 255), mal Stärke und `lightMult` aus `obstcls.ini`, höchstens 255, mal Farbe. Zeigt die Ecke von der Sonne weg (Kosinus `c < 0`), wird die Summe mit `-c` malgenommen, begrenzt auf 0,5 bis 1.

**Schatten** (`0x416370`, `0x416510`, Raster `0x45d130` und `0x45a580`):

1. Maske 256x256. Jedes Dreieck jedes Hindernisses wird von der Sonne aus auf die Ebene z = -4 (intern) geworfen.
2. Maske x = Welt x * 2 * Breite / (200 * (Breite - 1)), y entsprechend. Ecke = gerundetes (x + 0,5).
3. Gefüllt wird mit ganzen Zahlen in 1/256, je Zeile von links bis vor rechts.
4. Ein Gitterpunkt mittelt die 2x2 Texel ab (2 Spalte, 2 Zeile): gesetzt zählt `shadow_level`, frei zählt 255.
5. Bodenlicht = Licht * Mittel / 256.

**Texturstufe** (`0x4b542c`, Stufen `0x4bf5cc`): zu jeder Textur gibt es eine halb so große (Mittel aus 2x2, nächste Farbe der Palette). Ein Dreieck nimmt sie, sobald eine der vier Ableitungen du/dx, dv/dx, du/dy, dv/dy (Texel je Bildpunkt, mit Vorzeichen) größer als 1 ist. Die Engine nimmt das reine Mittel ohne Palette.

**Farbe:** Texel * Licht / 256, Ausgabe in RGB565. Die Engine rundet das fertige Vorschaubild auf RGB565.

**Rauch:** das Material `ANI-SMOKE` (nur `AIR-SMOK`) zeichnet das Original nicht als deckende Fläche. Die Engine lässt es weg, wirft aber seinen Schatten (beides am Vergleich gemessen, wie das Original den Rauch zeichnet, ist nicht gelesen).

**Beide Renderer gleich:** der Pixelshader `engine/gfx/light.hlsl` rundet selbst, die GPU rundet beim Schreiben sonst anders als die Software. `gfx_renderers_match` und `preview_renders_every_map` prüfen es Pixel für Pixel.

Offen:

- `.flp` (2048 Bytes, 128x128 Bit, Index y*128+x) wählt je Zelle die andere Diagonale der zwei Bodendreiecke (Taste F im Original schaltet es). Die Richtung ist nicht geprüft, die Engine liest es nicht. Am Vergleich ändert es fast nichts.
- Bytes 2 und 3 der Zelle sind eine zweite Textur (-1 keine). Auf bestimmten davon wirft das Original keine Schatten. Die Engine wertet beides nicht aus.
- Texturen mit dem Merkmal `0x4000` im Index zeichnet das Original ohne Licht und animiert.
- Das Original verwirft abgewandte Flächen. An den Prüfpunkten ändert das keinen Pixel, die Engine tut es nicht.
- `.shd` (2 Karten) und `.lgd`: unbekannt, nicht benutzt.


## Werkzeuge

```sh
uv run --no-project python -I tools/pak.py extract <Spielordner>/DATA/DATA/PAK .tmp/pak
uv run --no-project python -I tools/formats.py .tmp/pak
uv run --no-project python -I tools/render_map.py .tmp/pak a-01 .tmp/a-01.png
uv run --no-project python -I tools/test_pak.py
uv run --no-project python -I tools/test_formats.py
```

Die Werkzeuge, die Spieldaten lesen, setzen sich über `tools/guard.py` eine harte Speichergrenze. Entpackte Spieldaten bleiben lokal.

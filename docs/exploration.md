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
| `.bf` Bytes 7 und 8 | Verschiebung der Gitterecke in x und y (Abschnitt „Licht, Schatten und Texturstufen“) | belegt |
| `.bf` Bytes 4 und 5 | Lage der Bodentextur und der zweiten Lage in der Zelle: Vierteldrehungen 0 bis 3, +4 u gespiegelt, +8 v gespiegelt | belegt (Exe und Vergleich) |
| `.dct` | 138 Texturnamen aus `bkg/` | belegt |
| `.map` | je Zeile `Objekt,x,y,Drehung,Schalter` in Zellen; alle 13490 Namen stehen in `obstcls.dat`, Drehung 0 bis 3 in Vierteln (einmal 4), die letzte Zahl setzt das Objekt je Stufe um 75 tiefer | belegt |
| `.ir` | Anzahl, dann je Zeile sechs Zahlen, **vermutet** `x y Spieler Waffe Beine Extra` (die Anzahl stimmt in allen 44 Karten): Startroboter. In Mission A1 neunmal Waffe 8 (Laser), passend zur Missionsbeschreibung | vermutet |
| `.trg` | Auslöser als Text: `pos:(x,y) obst_pos:(x,y) type: n name: gateani\|switch` | belegt |
| `.lts` | Lichter als Text: Ort, Farbe, Stärke, Reichweite | belegt |
| `.ini` | Schatten, Umgebungslicht, Nebel | belegt |
| `.flp` | 2048 Bytes, ein Bit je Zelle eines 128x128-Rasters: gesetzt teilt von rechts oben nach links unten statt von links oben nach rechts unten | belegt (Exe und Vergleich) |
| `.lgd` | 560 Bytes, vier Sätze zu 0x8c Bytes: die Hauptbasen (Abschnitt „Missionsansicht“) | Zustand, Ort und Ringzahl belegt, Rest nicht gelesen |
| `.shd` | 256x256 Bytes, nur die Werte 255 und 80; es gibt zwei, `a-03` und `b-09`, mit gleichem Inhalt. Keine Exe (CD und GOG) nennt die Endung | unbenutzt (belegt an den Exe-Dateien), **vermutet** ein liegengebliebener Stand der Schattenmaske |

Alle 44 Karten samt Modellen und Texturen ihrer Hindernisse liest die Engine (Testfall `map_reads_all_maps`). `maps/a-10/a-09/` ist eine versehentlich mitgelieferte Kopie, keine Karte. Dem Modell des Bodenschalters fehlt die Textur `elemtxt/switch.3df`.

`tools/render_map.py` zeichnet eine Karte von oben aus `.bf`, `.dct`, den Texturen und `.map`. Bei `a-01` passen Gräben, Pfeile und die Objektreihen an den Grabenrändern zusammen. Das Spiel spiegelt die y-Achse nicht (Orakel).

### Hindernisse

- `obstcls.dat`: `Klasse,Modell,Breite,Tiefe[,Standbild]`.
- `elements/<name>.m`: Grundfläche als Raster (`X`, `H`, `.`), zweite Lage nach `-`.
- `obstcls.ini`: Lage, Maßstab, Licht und Ton je animiertem Objekt. Das ruhende Bild braucht davon nur `lightMult`, den Rest braucht der bewegliche Teil (unten, „Bewegung“).

So stehen die Modelle auf der Karte (umgesetzt in `engine/game/preview.cpp`; Maßstab und Drehung aus der GOG-Exe gelesen, `0x45b500` und `0x45da20`, und an Probekarten im Orakel geprüft):

- **Maßstab:** Bei Klassen mit Breite und Tiefe wird der Teil des Modells, der auf dem Boden steht (Ecken mit |z| < 2), auf Breite x 200 und Tiefe x 200 gestreckt und in die Ecke der Zelle geschoben; z mit dem größeren der beiden Faktoren. Bei `0,0` bleibt das Modell, wie es ist, die Größe in Zellen kommt aus seinen Teilen mit `box` im Namen. Diese Teile werden nie gezeichnet.
- **Drehung:** in Vierteln um den Modellursprung (x' = -y, y' = x), dann zurückgeschoben um (Tiefe, 0), (1, Tiefe) oder (0, 1) Zellen. Nach halber und Dreivierteldrehung ist es nur eine Zelle statt der Modellgröße, so macht es das Original. Auch die belegten Zellen liegen dann links (Drehung 2) bzw. oberhalb (Drehung 3) der Kartenzelle (`0x45e7e0`, Zellen am Orakel mit `peek` gelesen, umgesetzt in `engine/game/grid.cpp`).
- **Höhe:** nur die letzte Zahl der `.map`-Zeile, nicht der Boden darunter.
- **Animierte Klassen** (mit Standbild): die Vorschau zeigt das Standbild. Das bewegliche Modell kommt im ersten Bild seiner `.msa` dazu, bei den Toren wie bei allen anderen (`v' = (v - Drehpunkt) * M + t`, Lage wie in „Bewegung“). In der Mission bewegt es sich mit dem Zustand des Tors (unten, „Tore und Bodenschalter“). `lightMult` gilt nur für das bewegliche Modell, das Standbild daneben bekommt 1 (**vermutet**, am Orakel an den Torrahmen von Mission 4 gesehen, in der Exe nicht nachgelesen). Geschütze sind eingefahren, bei `spot*` ist es der Scheinwerfer selbst, den das Original nicht zeichnet (unten, „Scheinwerfer“). In der Mission bewegt er sich (unten, „Bewegung“).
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

## Startablauf (belegt an Videos und Exe)

Die Zustände heißen in `rr_soft.exe` `GUI_MODE_*`, die Sprungtabelle liegt bei `0x4aabe0`.

| Start | Ablauf |
|---|---|
| erster (`LastSidePlayed=0` in `rrumble.ini`) | Logos, Ladebild, Intro-Filme, Präsident, Wahl der Seite, Briefingraum mit der Vertreterin |
| jeder spätere (`LastSidePlayed=1` oder `2`) | Logos, Ladebild, Tore gehen auf, Hauptmenü (Antworten von Zuom IV, ohne Begrüßung) |
| „Neue Kampagne starten“ | Tore schließen, werden schwarz (22 Schritte zu mindestens 60 ms), Intro-Filme, Präsident, Wahl der Seite |

- `GUI_MODE_INTRO` (`0x4e3600`) kehrt sofort zurück, wenn `LastSidePlayed` nicht 0 ist; `GUI_MODE_SELECT_SIDE` (`0x4e4b60`) wählt dann die gespeicherte Seite ohne Bild.
- „Ja“ auf die Frage nach einem neuen Spiel setzt `LastSidePlayed=0` (`0x4cc255`); die Wahl der Seite setzt 1 oder 2.
- Videos (Anfang von [1LJczjHetI0](https://www.youtube.com/watch?v=1LJczjHetI0), [2e0Oc1vEpac](https://www.youtube.com/watch?v=2e0Oc1vEpac), [oLS3Bld2FcE](https://www.youtube.com/watch?v=oLS3Bld2FcE)) zeigen den späteren Start; das Orakel läuft mit `LastSidePlayed=0` und zeigt darum den ersten.
- Das Abschalten wie bei einer Bildröhre am Ende der Logos steckt in `rr-logo.avi` selbst.
- Die Engine merkt die Seite als `last_side` in `roborumble.ini`. Das Ladebild (`loading.tga` mit Balken) zeigt sie nicht: ihr Laden dauert unter einer halben Sekunde und liegt vor dem ersten Logo.

## Filme vor dem Menü (belegt aus der Exe)

Umgesetzt in `engine/game/films.cpp`, gelesen aus `rr_soft.exe` (Start `0x51d9e0`, Intro `0x4e3600`, Wiedergabe `0x4ebfb0`, Überblenden `0x4eb8d8`). Das Orakel kann keine Filme zeigen (sie scheitern dort absichtlich), Bildvergleiche gibt es deshalb nicht.

| Film | Lage (x, y) | Zeilen | Untertitel (Grundlinie) |
|---|---|---|---|
| `topware.avi` | 0, 80 | jede | keine |
| `logo.avi` | 80, 112 | jede | keine |
| `rr-logo.avi` | 0, 60 | jede zweite | keine |
| `intro0.avi` | 0, 60 | jede zweite | `intro0.dsc`, 405 |
| `intro.avi` | 0, 40 | jede zweite | `intro.dsc`, 420 |
| `intro1.avi` | 0, 60 | jede zweite | `intro1.dsc`, 360 |

- „Jede zweite“: jede Filmzeile landet in jeder zweiten Bildschirmzeile, dazwischen bleibt Schwarz; waagerecht 1:1.
- Esc oder Leertaste beendet die laufende Gruppe (Logos bzw. Intro). Die Engine nimmt zusätzlich den Mausklick (eigene Zutat).
- Lief `intro1.avi` bis zum Ende, wartet das Original 4 Sekunden.
- `intro0.avi` und `intro1.avi` sind ganz schwarz: nur Sprecher und Untertitel.
- `.dsc`: erste Zeile `no=N`, dann `<Sekunden> -><Text>`, `@` bricht um, leerer Text löscht. Zeilen um x = 320 zentriert, Abstand Schrifthöhe + 5. Wechsel: der alte Text blendet über 4 Filmbilder nach Schwarz aus, dann der neue über 4 ein.
- Welche Schrift das Original nimmt, ist nicht bestimmt: die Engine nimmt `eusml1` (**vermutet**).
- Die Farbumrechnung macht im Original die Intel-DLL: die Engine rechnet BT.601 mit Schwarz bei 16 (**vermutet**).
- Alle neun Filme bestehen nur aus Schlüsselbildern (ein Band je Ebene, eine Kachel). Der eigene Decoder liefert alle 3845 Bilder und den Ton bitgleich mit ffmpeg 7.1.1 (`tests/test_video.cpp`).
- `outro.avi`, `outro2.avi` und `aliens.avi` gehören in die Kampagne, siehe „Ende der Kampagne“.
- Die GOG-Fassung hat keine Filme (kein `PAK2`): dann beginnt das Programm mit dem Präsidenten.

## Vorspann und Anführerwahl (belegt am Bild des Originals)

Umgesetzt in `engine/game/menu.cpp`.

- Beim ersten Start beginnt das Programm (nach den Filmen) mit dem Gespräch des Präsidenten: acht Sätze aus `intro.scr` (`president_text`, `side_a_text`, `side_b_text`, ein `\` am Zeilenende setzt den Satz fort) vor `intro/prestalk.tga`, weiter mit der linken Maustaste. „Neue Kampagne starten“ führt wieder hierher.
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

Mit Licht, Schatten und Texturstufen (Abschnitt darunter) weichen am ganzen Bild ab (Stand 2026-12-20): `br-1` 0,601 %, `br-2` 0,373 %, `b-br-1` 0,801 %, `b-br-2` 0,632 %. Bei `b-br-2` sind die acht Startroboter der `.ir` ausgenommen.

Offen:

- Startroboter, Basis (Strudel) und Effekte sind keine Hindernisse, sie fehlen in der Vorschau noch. In `b-br-1` liegen allein auf der Basis rund 0,40 Prozentpunkte.
- In `b-br-2` sind die Rohre am oberen Rand der Grube noch etwas heller als im Original. Es ist die Deckfläche des Standbilds `11still` (Zelle 16,8). Seit die Ecken ihre Normale teilen (unten), ist der Abstand kleiner, der Rest ist nicht erklärt.
- Von den animierten Hindernissen zeichnet das Original immer auch den beweglichen Teil (`0x4a7cb0`), mit eigenem Licht aus sechs Richtungen und um `level` und `disp_x/y` aus `obstcls.ini` versetzt. Die Engine zeichnet ihn seit ROB-5475 überall: die Missionsansicht bewegt ihn (unten, „Bewegung“), die Vorschau zeigt ihn im Ruhebild (erstes Bild der `.msa`, Tick 0). In `b-br-2` liegen die beiden `11ani` der Grube (Zellen 16,8 und 22,8) in einem Feld von 50 x 19 Pixeln; darin weichen 14,3 % der Pixel ab (>24 je Kanal), mittlerer Abstand 6,03 (ohne den beweglichen Teil 17,8 % und 7,39). Der Rest dort ist der rote Rand der Grube, der im Bild des Originals eine Zeile höher liegt (**nicht erklärt**).

## Licht, Schatten und Texturstufen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/light.cpp` und `engine/game/preview.cpp`. Die Adressen nennen die gelesene Stelle. **Belegt** heißt hier: aus der Exe gelesen, und die Vorschau trifft damit die vier Prüfpunkte (unten). Was daran nur gelesen und nicht einzeln gemessen ist, steht unter „Offen“.

**Werte** (`0x40c204`, `.ini` der Karte): `[shadow] lightX/Y/Z` ist die Sonne, `shadow_level` die Helligkeit im Schatten von 255 (ohne Eintrag 20, so bei 2 Karten), `battlefieldAmbient` und `obstacleAmbient` das Grundlicht (ohne Eintrag 40). Die Sonne steht ohne Eintrag bei z = -20000. Aus `adjust.ini`: Licht am Boden höchstens 190, Sonnendämpfung mindestens 0,5.

**Lichter** (`0x416990`, `.lts`): x, y, z, Farbe r g b, Reichweite, Stärke. Die Reichweite ist ein Quadrat des Abstands.

**Boden** (`0x463340`), je Gitterpunkt, ohne Normale und ohne Höhe: Start beim Grundlicht; jedes Licht mit waagrechtem Abstandsquadrat `d2 < Reichweite - z*z` gibt `Farbe * (1 - d2 / (Reichweite - z*z)) * 255 * Stärke` dazu. Höchstens 190, gerundet zur geraden Zahl.

**Gitterpunkte** (`0x462be0`): die Bytes 7 und 8 der Zelle verschieben die Ecke in x und y um 0, -30, -20, -10, 10, 20, 30 oder 0. Liegt die Ecke tiefer (Byte 6 nicht 0), bleibt sie im Raster.

**Hindernisse** (`0x403dc0`, Normalen `0x4084b4`), je Ecke: die Normale ist die Summe der Flächennormalen aller verschweißten Ecken (unten), auf Länge 1 gebracht. Start beim Grundlicht; jedes Licht mit räumlichem `d2 < Reichweite` und positivem Kosinus zur Normale gibt `v = 255 * Kosinus * (1 - d2 / Reichweite)` (bei `d2 < 0,09 * Reichweite` immer 255), mal Stärke und `lightMult` aus `obstcls.ini`, höchstens 255, mal Farbe. Zeigt die Ecke von der Sonne weg (Kosinus `c < 0`), wird die Summe mit `-c` malgenommen, begrenzt auf 0,5 bis 1.

**Gemeinsame Ecken** (`0x402470`, `0x45e120`, `0x45e1e0`, `0x4040fd`, `0x404150`): Ecken aller Hindernisse, die auf jeder Achse weniger als 5 Einheiten auseinander liegen, teilen sich eine Normale und eine Farbe. Nach dem Verschweißen addiert das Original die Flächennormalen jeder Ecke in die Normale der gemeinsamen Ecke, alle anderen kopieren sie. So wird zum Beispiel die Kante zwischen Deckfläche und Seitenwand schräg beleuchtet. Danach beleuchtet es Objekt für Objekt in Listenreihenfolge, jede Ecke schreibt ihre Farbe in den gemeinsamen Platz, der letzte Schreiber gewinnt, dann lesen alle. Neue Objekte hängt es vorne ein, also gewinnt die letzte Ecke des ersten Objekts der `.map`.

**Schatten** (`0x416370`, `0x416510`, Raster `0x45d130` und `0x45a580`):

1. Maske 256x256. Jedes Dreieck jedes Hindernisses, das nicht in Wasser, Säure oder Eis steht (`0x45e2b0`), wird von der Sonne aus auf die Ebene z = -4 (intern) geworfen.
2. Maske x = Welt x * 2 * Breite / (200 * (Breite - 1)), y entsprechend. Ecke = gerundetes (x + 0,5).
3. Gefüllt wird mit ganzen Zahlen in 1/256, je Zeile von links bis vor rechts.
4. Ein Gitterpunkt mittelt vier Texel (`0x416455`): die Spalten 2x und 2x+1 in den Zeilen 2y und 2y+2, die Zeile dazwischen fehlt. Gesetzt zählt `shadow_level`, frei zählt 255.
5. Bodenlicht = Licht * Mittel / 256.

**Texturstufe** (`0x4b542c`, Stufen `0x4bf5cc`): zu jeder Textur gibt es eine halb so große (Mittel aus 2x2 je Kanal, abgeschnitten, dann die nächste der 256 Farben der Palette nach quadratischem RGB-Abstand, die erste gewinnt). Ein Dreieck nimmt sie, sobald eine der vier Ableitungen du/dx, dv/dx, du/dy, dv/dy (Texel je Bildpunkt, mit Vorzeichen) größer als 1 ist. Die Palette ist die NCC-Tabelle der YIQ-Textur. **Vermutet:** die Gammatabelle `0x537a60` ändert sie nicht.

**Farbe:** Texel * Licht / 256, Ausgabe in RGB565. Die Engine rundet das fertige Vorschaubild auf RGB565.

**Flüssigkeiten** (`0x468800`): eine Zelle mit zweiter Lage, deren vier Ecken nicht alle auf Höhe 0 liegen, bekommt eine Fläche bei Höhe -60 (intern 60), Wasser und Säure mit einer Welle von 10. Sie hat keine Textur: das Original verodert eine Farbe aus einer Tabelle mit dem 16-Bit-Bildpuffer (Wasser 0,16,160, Säure 0,64,0, Eis 128,128,128 aus `adjust.ini`), heller bei mehr Bodenlicht. Beide Renderer der Engine verodern ebenso (ROB-5492): die Farbe mal Licht der Ecken wird in 16 Bit in das Bild geodert, mit Tiefentest ohne Tiefenschreiben. Direct3D 9 kann nicht verodern, deshalb liest `engine/gfx/glow.hlsl` (Eintrag `lit`) eine Kopie des Bildes, wie beim Strudel der Basen (`draw_glow`). Die Engine zeichnet die Fläche vor den Hindernissen (das Original zuletzt) und eine halbe Einheit tiefer, sonst entscheiden die Renderer die Schnittlinie verschieden. In der Vorschau steht die Welle bei Zeit 0, in der Mission läuft sie (unten, „Bewegung“).

**Beide Renderer gleich:** der Pixelshader `engine/gfx/light.hlsl` rundet selbst, die GPU rundet beim Schreiben sonst anders als die Software. `gfx_renderers_match` und `preview_renders_every_map` prüfen es Pixel für Pixel.

Offen:

- **Animierte Texturen** (Merkmal `0x4000`, ohne Licht): keine der 45 Karten hat es am Boden oder in der zweiten Lage, die Engine baut das nicht. Unter den Modellen setzt der Lader es für Materialien mit `ANI-`, auf den Karten ist das nur der Rauch von `AIR-SMOK` (`ANI-SMOKE`, `elemtxt/dymek/s*`).
- **Himmel** (ROB-6657): das Original zeichnet keinen. Bei jeder Neigung und am Kartenrand ist außerhalb der Karte Schwarz (Orakel), die Archive enthalten keine Himmelstextur, die Karten keine solche Einstellung. Bewegt sind am Boden nur die Wellen auf Wasser und Säure.
- **Rauch:** im Vorschaubild des Originals ist an dieser Stelle (`b-br-2`) keiner zu sehen, als Fläche gezeichnet steigt die Abweichung von 0,736 auf 0,813 %. Die Engine lässt die Rauchflächen weg und wirft ihren Schatten. Wie das Original den Rauch in der laufenden Mission zeichnet, ist nicht gelesen; was `disable_smoke=1` in `adjust.ini` abschaltet, ist nicht geprüft.
- Das Original verwirft abgewandte Flächen. An den Prüfpunkten ändert das keinen Pixel, die Engine tut es nicht.
- **Nur gelesen, nicht gemessen:** beim Neubeleuchten rechnet das Original das Standbild mit Faktor 1 (`0x45a4c0`), `lightMult` eines animierten Hindernisses gilt nur seinem beweglichen Teil. Die Engine macht es so (`engine/game/preview.cpp`, `beside`): das Standbild bekommt 1, der bewegliche Teil `lightMult`.


## Missionsansicht (aus `rr_soft.exe` GOG 1.08 gelesen und am Bild verglichen)

- Die Kamera beginnt nicht bei der ersten Kamera der `.seq`: sie fliegt von der Kartenmitte (Blickrichtung 128, Neigung -45, 1,5-facher Abstand) zur eigenen Basis (`camera_rot_angle`, `camera_view_angle`, `camera_z` aus `adjust.ini`), Schrittweite `camera_move_speed` je Bild, Verlauf als Sinus. Tasten wirken erst danach.
- Schwenken mit Pfeiltasten oder am Bildrand (5 Pixel), Drehen mit Entf und Bild ab, Zoom mit Einfg und Bild auf, Neigen mit Pos1 und Ende (-35 bis -10). Die Werte stehen in `adjust.ini`. Enter dreht die Kamera auf die nächste Vierteldrehung (`0x409d10`, 10 Bilder; die Engine nimmt den Flug der Sprünge, 15 Bilder).
- `.lgd`: vier Sätze zu 0x8c Bytes, eine Hauptbasis je Satz. Byte 0 Zustand (0 keine, 3 mit Strudel), ab 0x0c drei Floats (x, y, z), ab 0x28 die Zahl der Ringe (i32).
- Strudel: `effect/base/baza_r`, `baza_y`, `baza_g` mit `.msa`, ein Bild des Spiels je Animationsbild (Umlauf 200). Darüber `effect/romb/romb-1` bis `romb-4`, drehen um `cukierek_rotate_speed` je Bild.
- Beide leuchten: der Texel wird in 16-Bit-Farbe bitweise mit dem Bild verodert, der Tiefenpuffer wird geprüft und nicht geschrieben (`Renderer::draw_glow`, `engine/gfx/glow.hlsl`).
- Der Software-Rasterer des Originals bildet Texturen affin ab, ohne perspektivische Korrektur. Die Engine tut es seitdem auch, auch in der Vorschau.
- Die Engine läuft mit festen 60 Bildern je Sekunde, das Original hat keine Grenze.

**Bewegung** (`rr_soft.exe` GOG 1.08, gelesen und im Orakel gemessen, ROB-5421; umgesetzt in `rr::animate`, `engine/game/preview.cpp`):

- **Welle** (`0x468800`): sie läuft mit dem Bildzähler (`0x535b30`, je Bild +1, ab Missionsstart). Phase einer Ecke in 256steln: `(Zeile + 2 * Spalte) * 64 + 2 * Zähler`, ein Umlauf dauert also 128 Bilder. Eis steht still.
- **Animierte Hindernisse** laufen mit den Spieltakten, nicht mit den Bildern: im Orakel 10 Takte in 16 Bildern, also 5 in 8 wie bei den Robos. Der Startversatz des Originals von rund 5 Takten ist nicht nachgebaut.
- **Lage** (`0x4a7cb0`, `0x4224f0`): Blickrichtung `Drehung * 64 + angle + 64`, Ort ist die Zellmitte plus `disp_x/y` der Drehung plus `centerX/Y` mitgedreht, `loadScale` skaliert Modell und Verschiebung. Der tiefste Punkt jedes Animationsbilds steht `level` unter der Höhe der `.map`-Zeile. `active=1` hält das erste Bild (außer `19ani`). Die Tore (`gat*`) stehen still, bis ein Bodenschalter sie öffnet. Das Material `ANI-SMOKE` wird nicht gezeichnet.
- **Licht** (`0x4a8dd0`): sechs Seiten, Start `0,8 * AnimatedObstacleAmbient` (`animated_obstacle_static_light_mult`). Je Licht in Reichweite `v = 0,8 * 255 * (1 - d2 / Reichweite)`, bei `d2 < 0,09 * Reichweite` 255, mal Stärke und `lightMult`. `ambient=1` gibt das auf alle Seiten, sonst nach der Richtung des Lichts. Je Ecke zählen die drei zugewandten Seiten mit dem Betrag der Normale, in 16 Stufen.
- **Vergleich** A1, Kamera und Bildzähler wie im Original, ohne Anzeige und Zeiger. Weil A1 kein animiertes Hindernis hat, standen für den ersten Punkt fünf davon in der Kartenkopie des Orakels. Startansicht (Bild 653): abweichende Pixel 15,96 % ohne Bewegung, 12,13 % mit; auf den Pixeln der beweglichen Teile 64,9 % und 15,9 %. Säurebecken (Kamera 2000, 1250, Bild 834): 10,73 % und 10,21 %, 32 Bilder später 8,21 %. Die Änderung über 32 Bilder korreliert mit 0,80. Der Rest liegt in der Flüssigkeit (dort 14 bis 18 %, sonst 2,4 %), **vermutet** vor allem, weil die Engine addiert statt zu verodern.
- **Verodern** (ROB-5492, `scenarios/acid.txt`, Bildzähler 683 und 715 des Originals, im Test Bild 811 und 843 derselben Welle): abweichende Pixel im ganzen Bild vorher 10,52 % und 7,35 %, nachher 9,36 % und 5,22 %; in den Zeilen 250 bis 340 (Becken) 31,1 % und 23,8 %, nachher 26,0 % und 15,5 %. Beide Renderer liefern dieselben Pixel. Dass der Blend die Ursache war, ist damit **belegt**, aber nur zum Teil: Wo die Ausrichtung stimmt, ist das Ergebnis pixelgleich (Grün und Rot wie im Original). Den Rest macht der wackelnde Boden der Grube (ROB-5574, nächster Punkt).
- **Boden unter Flüssigkeiten** (`0x464b30`, Flag aus `0x463340`, ROB-5574): eine Ecke in der Grube (Tiefe 1 bis 4), deren Zelle Wasser oder Säure hat (nicht Eis), wird bewegt. Je Bild rückt jede Achse für sich mit halber Chance (`rand()`) einen Schritt in der Versatztabelle `0x52f108` weiter: ab Eintrag 7 eine Dreieckswelle aus 48 Schritten zu 0,25, 3 Einheiten in beide Richtungen. Boden und Oberfläche teilen die Ecke. Nur sichtbare Ecken rücken weiter, sie starten also in Ruhe.
  - **Nachbau:** ein Schritt jedes zweite Bild, die Phase je Ecke und Achse fest (**vermutet** gleichwertig fürs Auge), alles wiederholt sich nach 96 Bildern, mit der Welle nach 384. Die Folge von `rand()` ist nicht nachgebaut, darum weicht ein Bildvergleich im Becken weiter ab (Zeilen 250 bis 340: 26,8 % und 19,7 %).
  - **Belegt** an Bild 683 und 715: mit den aus dem laufenden Original gelesenen Indizes (`peek 0xb59974 + (y * 128 + x) * 16`) eingesetzt sinkt der Rotkanal im Becken von 21,7 % und 12,1 % auf 0,89 % und 0,78 %, die Zeilen 250 bis 340 von 26,0 % und 15,5 % auf 2,05 % und 2,22 %. Die frühere Vermutung (andere Paare im Pixel) war falsch.
- **Nicht nachgebaut:** dynamisches Licht (Geschosse) auf beweglichen Teilen und Schatten beweglicher Teile.

**Zeilen und Texel** (`rr_soft.exe` GOG 1.08, gelesen und am Bild verglichen, ROB-5405):

- Auf einer heutigen CPU läuft der MMX-Zweig: Zeilenbau `0x4b542c` (aus `0x4c1060`), innere Schleifen `0x4e6b79` (Objekte, Tiefentest je Bildpunkt) und `0x4e6571` (Boden). `0x4e58f0` ist die Schleife ohne MMX.
- Texturkoordinaten in 16.16, abgetastet an ganzen Bildpunktkoordinaten. Erste Zeile `round(y_oben + 0,5)`, obere Hälfte bis `round(y_mitte - 0,4999999)`, untere bis `round(y_unten - 0,5)` (Rundung zur geraden Zahl). Gerechnet wird in `double` (`0,4999999` steht als double bei `0xe5a080`): in `float` fiele an einer waagrechten Kante auf ungerader Zeile diese Zeile weg (Mission 4, Zeile 239). X in 16.16, erste Spalte `(XL >> 16) + 1`, letzte `XR >> 16`. u und v am Zeilenanfang gelten an der genauen linken Kante und landen im ersten ganzen Bildpunkt rechts davon.
- Der Boden schreibt je zwei Bildpunkte (ungerade Spalte und die gerade rechts davon). Der zweite nimmt das v des ersten, also `v - dv/dx`. Beginnt eine Zeile auf einer geraden Spalte, steht dieser Bildpunkt allein. In der geraden Ansicht ist `dv/dx = 0`, sichtbar wird es erst beim Drehen.
- Dreiecke werden im Raum am Bildausschnitt 0,5 bis 637,5 mal 0,5 bis 477,5 beschnitten. Die neuen Ecken bekommen perspektivisch richtige u und v, dazwischen wird affin abgebildet.
- Projektion (im laufenden Spiel ausgelesen, `peek`): Ausschnitt 637x477, Brennweite 637 waagrecht und 596,25 (477 / 0,8) senkrecht, Mitte bei Spalte 319 und Zeile 239.
- Die halbe Textur wird je beschnittenem Dreieck gewählt.

Die Engine macht daraus in `add_rows()` (`engine/game/preview.cpp`) einen Streifen von einem Bildpunkt Höhe je Zeile, die beide Renderer gleich zeichnen. Den Paar-Versatz trägt `Vertex::pair`. Leuchtende Dreiecke bleiben ganz (Direct3D kopiert für jedes das Bild). Die Vorschau nimmt die Zeilenregeln ohne den Paar-Versatz: mit ihm wichen alle vier Briefing-Bilder stärker ab (**vermutet:** sie zeichnet den Boden mit der anderen Schleife, nicht nachgesehen).

**Vergleich** (Stand 2026-12-20): `06-a1-start` 0,47 %, `07-a1-moved` 0,69 %, `08-a1-turned` 0,85 %, `09-a1-zoomed` 0,79 %, `10-a1-tilted` 0,45 % (davor 2,9 bis 5,9 %). Die Renderer unterscheiden sich in 0 bis 4 Pixeln.

Offen:

- Modelle (ROB-5479): die Regel steht in `rr_soft.exe` `0x4078e4`, einmal je Modell beim ersten Zeichnen (belegt, aus dem Code gelesen). Pass A, über alle Punkte aller Objekte: `u = rint(u * 100 - 0,5) * 0,01` (rint rundet auf gerade, FISTP), nur u, v bleibt. Dann der Block, auf dem das ganze Modell liegt: Minimum und Maximum von u und v, je `rint(x - 0,4999999)`; sind beide Blöcke in u und in v gleich, zieht Pass B diesen als Grundwert ab, sonst 0. Pass B, je Dreieck und Ecke, nur wenn der Punkt noch nicht umgerechnet ist (Merker `+0x24`, -1,0 vor und 1,0 nach der Umrechnung): `u16 = rint((u - Grundwert_u) * Breite)` und `v16 = rint((v - Grundwert_v) * Höhe)` mit Breite und Höhe der Textur des Dreiecks in Texeln (Eintrag `0x9caf0c + 0x18 * Nummer`, Versatz immer 0). Ein Punkt, den Dreiecke mit verschiedenen Texturen teilen, behält also die Umrechnung des ersten. Das ist `snap_to_texels` in `engine/assets/mesh.cpp`; die Engine behält Brüche, die jetzt auf Texelgrenzen liegen. Gemessen (Orakel, GOG): Missionsbilder von A1 0,18 bis 0,35 % auf 0,10 bis 0,29 %, Baubildschirm 1,11 auf 0,98 %, Briefing unter 1 %. Ohne die Rundung von u auf Hundertstel ist es etwas schlechter (0,111 statt 0,096 %), der Grundwert ändert hier nichts (die Texturen wiederholen sich). Vermutet: die Reihenfolge der Dreiecke nach dem Sortieren (`0x407870`) ist nicht nachgebaut, die Engine nimmt die Reihenfolge der Datei für "das erste Dreieck gewinnt". Ungeprüft: ob die Rundung auch die Kettengeschützrohre und Laserteile aus ROB-5436 erklärt, und vier weitere Stellen, die 16-Bit-u/v schreiben (`0x48f088`, `0x49423f`, `0x494298`, `0x4a0a50`).
- Das Licht wird im MMX-Zweig gerastert (Dithering). Liegt unter der Vergleichsschwelle und fehlt in der Engine.
- Affine Koordinaten auf einer Texelkante rundet die Grafikkarte anders als die Software: auf Spieldaten dürfen die Renderer in 1 von 50 000 Pixeln abweichen (`tests/support.h`), bei erfundenen Daten in keinem.
- Geschwindigkeit: ein Bild der Mission hat wegen der Zeilenstreifen rund 150 000 Ecken. Im Testlauf (mit Zurücklesen) rund 65 ms je Bild in Software (davor 60) und 62 ms mit Direct3D 9 (davor 77). Direct3D rechnet die Ecken dafür auf der Grafikkarte, ohne diese Fähigkeit dauert es rund doppelt so lang.

## Bauen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

Umgesetzt in `engine/game/world.cpp`.

- **Kosten** (`0x4b1c9c`): `MetalCost` der Waffe plus `MetalCost` der Beine aus `reflux.ini`, dazu je Extra ein fester Betrag aus der Exe (`0x4b1c64`: Nummer 6 kostet 300, 7 und 8 kosten 150, sonst 50; noch nicht gebaut). Der Baubildschirm zeigt für A1 die Preise 200 und 250, das passt.
- **Bauzeit** (`0x4b1d50`): eine Gerade durch die Punkte aus `adjust.ini`, ganzzahlig: `prod_time_1 + (Kosten - prod_cost_1) * (prod_time_2 - prod_time_1) / (prod_cost_2 - prod_cost_1)`, in Takten. Der Kauftipp „schnellere Produktion“ nimmt 9/10 davon, die Rechnergegner brauchen bei den Roten in Mission 10 nur ein Drittel der Zeit, in den Missionen 14 und 15 sechs Zehntel (`World::build_time`). Die Exe vergleicht dort mit 9, 13 und 14, ihre Missionsvariable `0xbccc24` zählt aber ab 0: sie ist direkt der Index in die Tabelle `0x52f4f0`, deren erster Eintrag der Aufbau von Mission 1 (`0x4f6270`) ist. `ProductionTimes` aus `level1.ini` geht nicht ein, `global_prod_time` nur im Mehrspieler.
- **Warteschlange** (`0x4b1e90`, `0x4b2020`): bezahlt wird beim Bestellen, je Spieler zählt nur der erste Auftrag herunter.
- **Takt** (`0x479561`): das Spiel rechnet `(Zeit seit dem Anker + 31) / 32` Takte und setzt den Anker nach 5 Takten neu. Bei 60 Bildern je Sekunde sind das 5 Takte in 8 Bildern (26,7 ms je Takt). Gemessen: MG auf 2-Bein (240 Takte) ist 384 Bilder nach dem Klick da, der Raketenwerfer auf 2-Bein (330 Takte) 528, beides auf 8 Bilder genau.
- **Missionswerte** (Tabelle `0x52f4f0`, je Seite 20 Einträge, A1 `0x4f6270`): jede Mission setzt in Code die Mittel beider Spieler, A1: 1600. Waffen und Beine von A1 laut Baubildschirm: MG, Raketenwerfer, 2-Bein.
- `.ir`: die neun Zeilen von A1 sind Spieler 1, Waffe 8 (Laser), Beine 8, ohne Extra.

**Keine Grenze für den Spieler** (ROB-5447). `max_robots=10` aus `adjust.ini` ist tot: die Exe lädt den Wert nach `0xa7d9b8` (Registrierung `0x41d5b8`) und liest ihn nirgends. Der Baubildschirm schickt die Bestellung ungeprüft (`0x419ffc`), die Annahme prüft nur Waffe und Geld (`0x4b1d0c`). Am Orakel belegt (`scenarios/limit.txt`): mit 20000 im Speicher werden 14 bestellte Robos alle gebaut, ohne Meldung. Die Engine hat deshalb keine Grenze.

Nur der Rechnergegner hat eine: in `0x4fd5f0` bestellt er erst, wenn seine Robos plus Warteschlange unter 12 sind (`0x4fd74d`, fest im Code, **nur gelesen**). Ähnliche Vergleiche mit 12 stehen bei `0x508e6e`, `0x50f96c` und `0x511dc3` (**nicht geprüft**). Gehört zum Bau der Rechnergegner.

**Roter Stern** (ROB-5456, belegt aus der Exe, deckt sich mit `docs/spielwissen.md`). Jede Missionsfunktion kopiert zwei Zeichenketten aus `+` und `-` (Waffen nach `0xb99fbc`, Beine nach `0xb99f9c`, die Stelle ist die Nummer des Teils) und schreibt die Mittel in die Spielerstruktur (+0xc). Umgesetzt als Tabelle `kRedStar` in `engine/game/world.cpp`.

| Mission | Funktion | Waffen | Beine | Mittel Spieler 0 bis 3 |
|---|---|---|---|---|
| 1 | `0x4f6270` | `++------` | `+-------` | 1600, 1600 |
| 2 | `0x4f7030` | `+++-----` | `+-------` | 1500, 2300 |
| 3 | `0x4f76d0` | `+++-----` | `+--+----` | 1600, 3000 |
| 4 | `0x4f8630` | `++++----` | `+--+----` | 1600, 1600 |
| 5 | `0x4f8910` | `++++-+--` | `++-+----` | 2400, 3000 |
| 6 | `0x4f9d20` | `++++-+--` | `++-+----` | 550, 3000 |
| 7 | `0x4fa790` | `++++-+--` | `++-++---` | 1600, 1600, 2000 |
| 8 | `0x4faa80` | `++++++--` | `++-++---` | 1600, 1600 |
| 9 | `0x4fbc20` | `++++++--` | `++-+----` | 5000, 1600 |
| 10 | `0x4fc840` | `+++++++-` | `++-+++--` | 2400, 5000, 1600, 1600 |
| 11 | `0x4fd480` | `+++++++-` | `++-+++--` | 2400, 1600, 1600, 1600 |
| 12 | `0x4fd560` | `+++++++-` | `++-+++--` | 5000, 2000, 2000, 2000 |
| 13 | `0x4fef10` | `++++++++` | `++++++-+` | 3900, 5000, 3000, 3000 |
| 14 | `0x4ffef0` | `++++++++` | `++++++++` | 3000, 15000, 3000, 3000 |
| 15 | `0x5013a0` | `++++++++` | `++++++++` | 3500, 15000, 3000, 3000 |
| 16 | `0x5166b0` | `++++++++` | `++++++++` | 5000, 5000 |

Karte, Basen (`.lgd`) und Startroboter (`.ir`) kommen aus `maps/a-NN/`. Mission 12 hat keine Basis, bis zu vier Spieler stehen auf einer Karte (7, 11).

Offen: Terraflux. Von den Missionsfunktionen sind nur Mittel, Teile und die Eingriffe an den Basen umgesetzt, nicht die Rechnergegner, Ziele und Sonderregeln (z. B. die zusätzlichen Roboter in 8, die sich erholende Basis in 14).

## Baubildschirm (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `engine/game/shop.cpp`.

**Öffnen und Schließen.** Die Leertaste öffnet ihn, solange die eigene Basis steht. Leertaste oder rechte Maustaste schließen, Esc ebenso (**angenommen**). Die Fertigung läuft weiter, während er offen ist (am Bild: der erste bestellte Robo steht direkt nach dem Schließen da).

**Plätze.** Acht für Waffen links, acht für Beine rechts, je mit Rechteck im 640x480-Bild, Lage des Modells, Abstand und Neigung aus einer Tabelle der Exe. Die Brennweite ist quer die Breite des Rechtecks, hoch 5/4 seiner Höhe. Platz n zeigt Teil n, das ist Red Star; Terraflux (Teile 8 bis 15) ist nicht gebaut.

**Robo in der Mitte.** Er steht am Ort, den die gewählten Beine in ihrem eigenen Platz haben, 67 tiefer, in einem eigenen Rechteck. Ein Klick darauf oder Enter bestellt.

**Drehung und Animation.** Ein Zähler, je Bild um 1: die Blickrichtung (256 = Vollkreis) und das Animationsbild zwischen `ShopLoopBegin` und `ShopLoopEnd`. Er beginnt beim ersten Öffnen bei 0 und wird nicht zurückgesetzt. Die Bilder des Originals passen mit 8 bis 268 Bildern nach dem Öffnen ohne Versatz.

**Licht.** Je Ecke, aus sechs Richtungen: die Anteile der Normale (Länge 15) zu den hellen Seiten werden addiert (v), dazu kommt `17 * v` je Farbkanal, ab v = 15 volles Weiß. Die hellen Seiten sind am Bild bestimmt (in den Achsen der Engine -x, -y und oben). Darunter liegt im Original, was die Mission zuletzt gezeichnet hat; die Engine nimmt ein festes Grau von 100 (**angepasst**). Die Normalen rechnet die Engine aus den Flächen, Ecken am selben Ort teilen sich eine (**angenommen**).

**Anzeigen.** Zwei rote Klammern um das gewählte Teil, 1 Pixel auseinander (`double_sel_frame`), gebaut für die ersten zwei Plätze jeder Seite. Beim Bestellen steigt eine rote Linie mit 8 Pixeln je Bild durch die Mitte, und „Robo bestellt" (lang 560, ohne Geld 561) schreibt sich Buchstabe für Buchstabe. „Preis" und „Geld" darunter. Unten die Tippzeile: beim ersten Öffnen lang 602, beim zweiten 605, mit blinkendem „TIP" (30 Bilder an, 30 aus). Zeiger `effect/mouse.pcx`.

**Beschreibung eines Teils** (`0x41cc00`, verglichen an `s08` und `s10` aus `scenarios/build.txt`). Ruht der Zeiger 14 Bilder (`hint_initial_popup_time`) auf einem angebotenen Teil, steht daneben der Name (lang 700 + Waffe oder 716 + Beine, Schrift `eusml2`), darunter ein Strich in `shop_underline_color` und die Werte in `plain.pcx` (Farben `shop_categories_color` und `shop_values_color`). Waffen: Feuerkraft (Tabelle `0x52c1d8` der Exe, Werte unter 0 sind die Worte lang 745 bis 749), Nachladezeit (`ReloadTime` / 15, gerundet), Reichweite (`ShootRange` / 200, abgeschnitten), Preis (`MetalCost`). Beine: Geschwindigkeit (Tabelle `0x52c218`), Panzerung (`InitialEnergy`), Preis. Unten endet der Block bei Zeile 440, rechts bei Spalte 620, sonst rückt er nach oben oder links. Einen Kasten zeichnet das Original nicht, die Einträge `shop_long_desc_*` aus `adjust.ini` werden geladen, hier aber nicht benutzt. Text und Strich sind pixelgleich mit dem Original. Extras (lang 732 ff.) fehlen.

**In der Missionsansicht.** Oben rechts das Geld. Ist ein Robo fertig, steht oben links „Robo fertiggestellt: MG + 2-Bein A." in Rot, höchstens fünf Zeilen; die erste verschwindet nach 300 Bildern, danach jede Sekunde eine. Unten links der Robo in Arbeit auf rotem Feld, eine Linie wandert mit dem Fortschritt 50 Pixel nach unten, daneben die Länge der Warteschlange.

**Töne.** `shop-on.wav` beim Öffnen und Wählen, `shop-off.wav` beim Schließen, `release.wav` beim Bestellen, `teksty.wav` je Schritt der Fertigung, `window.wav` und `scanner.wav` beim fertigen Robo.

**Vergleich** (`scenarios/build.txt`, `07-a1-bau` gegen `build-07-open` aus `tests/test_mission.cpp`): 1,4 % der Pixel weichen ab, fast alle in den Modellen (affine Texturen und Licht), ohne Versatz; der Rest des Bildes stimmt.

**Booster.** Die untere Leiste zeigt die gekauften, A1 bietet ohne Kauf keine an (siehe „Spion, Professor und Booster“).

## Spion, Professor und Booster (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `engine/game/menu.cpp` (Gespräche), `engine/game/shop.cpp` (Baubildschirm), `world.cpp` und `combat.cpp` (Wirkung), ROB-5460.

**Gespräche.** Der Spion (`a-spy.dlg`) verkauft je Mission einen Bericht über die Einheiten, für 400000 bis 600000 $ in Schritten von 50000, gewürfelt (`|SPY_PRICE`). Die Exe sperrt ihn in Mission 1 nicht. Der Professor (`a-proffs.dlg`) zeigt je Mission seinen Text `P_<n>`, danach `P_inventions`. `LISTBOOSTERS` (`0x4c818c`) zeigt neun Einträge und den Ausgang; was er noch nicht anbietet, heißt „???“, was nicht kaufbar ist, ist im Schachbrett gerastert. `BOUGHT_ITEM` schreibt die Exe nur mit 0 (`0x4cb150`), die drei eigenen Preistexte des Skripts erscheinen nie. Die Variablen der Gespräche gelten je Mission, nur `CURRENT_LEVEL`, `BOOSTERS`, `UPGRADES` und `INVENTIONS` bleiben (die letzten drei sind eigene Namen der Engine für die gekauften Waren). Die Zeile unter der Maus steht 1 Pixel weiter rechts.

**Preise.** Start mit 2,5 Mio. $. Booster 0 bis 5 kosten 1 Mio., Tarnung 15 Mio., die beiden Maximum-Booster 10 Mio. Ein gebauter Robo kostet mit Booster zusätzlich 50 (0 bis 5), 300 (Tarnung) oder 150 (Maximum), Tabelle `0x4b1c64`.

| Nr. | Booster | Wirkung | angeboten |
|---|---|---|---|
| 0 | Geschwindigkeit | Bewegung mal 2 | immer |
| 1 | Drehgeschwindigkeit | Drehen von Beinen und Kopf mal 3 | immer |
| 2 | Feuerkraft | Schaden mal 1,3 | immer |
| 3 | Reichweite | 400 Einheiten (2 Zellen) weiter | immer |
| 4 | Feuerfrequenz | Nachladezeit mal 0,7 | immer |
| 5 | Schild | Schaden am Robo mal 0,7 | immer |
| 6 | Tarnung | unsichtbar bis zum ersten Schuss | nach einem Maximum-Booster; kaufbar ab Mission 15 und mit genau einem |
| 7 | Maximum-Angriff | 2, 3 und 4 zusammen | wer 2, 3 und 4 hat, ohne Tarnung |
| 8 | Maximum-Verteidigung | 0, 1 und 5 zusammen | wer 0, 1 und 5 hat, ohne Tarnung |

Ein Robo trägt höchstens einen Booster, gewählt auf dem Baubildschirm; am Robo wird er nicht gezeichnet. Die Booster-Modelle in der unteren Leiste sind ohne Licht gezeichnet, so hell wie ihre Textur.

**Vereinfacht oder offen:** Der gewürfelte Spionpreis wird nicht mitgespeichert.

### Basis-Ausbauten und Geheimerfindungen (ROB-5463)

`LISTBASEUPGRADES` (`0x4c8ed0`) listet die Ausbauten paarweise: der erste eines Paars ist immer im Angebot, der zweite erst nach dem ersten; Gekauftes ist gerastert. `BUYRANDOMINVENTION` (`0x4ca8ea`) nimmt die erste Erfindung, die noch fehlt, sonst `P_no_secret_inventions`. Nach der Überraschung steht im Skript `P_acquired_secret`: diesen Knoten gibt es in keiner `.dlg`, die Exe zeigt dort die Quittung (Text 743).

| Nr. | Ausbau | Preis | Wirkung im Kampf (belegt aus der Exe) |
|---|---|---|---|
| 0 | schnellere Produktion | 3,5 Mio. | Bauzeit des Spielers mal 9/10 |
| 1 | billigere Produktion | 5 Mio. | Preis mal 9/10, auch für den Computer |
| 2 | Basisenergie +10 % | 4 Mio. | **keine**, kein Kampfcode liest den Merker (`0xbccc4d`) |
| 3 | Regeneration | 7 Mio. | die Basis lädt, wenn `recharger_timeout` Takte kein Treffer kam (`0x41e140`) |
| 4 | stärkere Explosion | 2 Mio. | Wellen der eigenen Basen mal 13/10 |
| 5 | größere Explosion | 4 Mio. | sie laufen 1,3-mal so weit |
| 6 | Explosion heilt | 5,5 Mio. | sie füllen eigene Robos auf |
| 7 | „nur 99 %“ | 3 Mio. | eine fremde Welle lässt einen Robo mit mehr als 10 Punkten auf 10; der nächste Takt der Welle nimmt sie (`0x49e870`) |

| Nr. | Erfindung | Preis | Wirkung |
|---|---|---|---|
| 0 | zuerst auf den Schwächsten | 9 Mio. | **keine** in der Exe, kein Kampfcode liest den Merker (`0xbccc55`) |
| 1 | 10 s unverwundbar | 9 Mio. | ein neuer Robo nimmt 300 Takte keinen Schaden |
| 2 | Selbstreparatur | 4 Mio. | nach 1800 Takten ohne Treffer 20 Punkte je Takt |

**Abweichung mit Absicht:** Ausbau 2 und Erfindung 0 wirken in der Engine so, wie der Professor sie verkauft (Basis 1320 statt 1200; Ziel ist der Gegner in Reichweite mit den wenigsten Punkten). Nicht nachgeprüft ist, ob eine andere Fassung als GOG 1.08 die beiden Merker liest. Dieselbe Funktion `0x41e140` lädt auch die Basis des Computers in Mission 14 von Red Star (Vergleich mit 13 bei `0x41e194`, die Variable zählt ab 0), das ist mit umgesetzt.

### Spielautomat (`bandit.cpp` der Exe, ROB-5463)

`engine/game/bandit.cpp`, nach `0x4f0fe0` (Fenster), `0x4f0cf0` (Takt) und `0x4f15b0` (Bild).

- Drei Walzen lesen denselben Streifen aus 30 Feldern (`0x534d48`), beim Öffnen gemischt. Häufigkeit: -5 % 8, -10 % 4, -15 % 4, +5 % 5, +10 % 2, +15 % 4, Daumen hoch (gratis) 1, Daumen runter (kein Verkauf) 2.
- Die Logik läuft mit `bandit_logic_speed` = 100 Takten je Sekunde; alle 5 Takte springt jede laufende Walze um `rand()` Felder. Knopf oder Leertaste hält die nächste Walze an. Die Chancen je Druck sind also die Häufigkeiten oben, Geschick spielt keine Rolle.
- Ergebnis ist die Summe der angehaltenen Walzen; drei gleiche oder je einmal -5, -10, -15 beziehungsweise +5, +10, +15 zählen doppelt. Ein Daumen beendet das Spiel sofort.
- Neuer Preis = Preis + Preis * Summe / 100. Reicht das Geld nicht, verfällt das Angebot. Nach einem Handel mit Booster oder Ausbau kommt statt der Antwort des Professors die Quittung (741, 742), sie bleibt bis zum Klick.
- Das Fenster gleitet von oben herein (6 Zeilen je Bild), schließt 3 s nach dem letzten Halt oder mit Leertaste oder Esc; der Kontostand ist solange nicht zu sehen.

Verglichen mit dem Orakel: Automat und Quittung liegen auf den Pixeln des Originals (Abweichung höchstens eine Farbstufe des 16-Bit-Bilds). Dabei berichtigt: in Antwortlisten belegt ein Eintrag 20 Zeilen je Textzeile plus 5, und ein zu breiter Kasten rückt nach links, bis sein Rand bei x = 631 steht.

## Laufen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

Umgesetzt in `engine/game/grid.cpp`, `path.cpp` und `world.cpp`. Zwei Laufbefehle stimmen mit dem Original Takt für Takt überein (`docs/oracle.md`).

**Zellen.** 200 x 200 Einheiten, je Zelle Flags. Beine betreten eine Zelle, wenn ihre Maske und die Flags kein Bit gemeinsam haben.

- Rand der Karte: `0x2800011`. Er wird nach den Hindernissen geschrieben und ersetzt, was sie dort eingetragen hatten (`0x45ae20`).
- Flüssigkeit: die Tiefe ist der höchste Pegel der vier Ecken. Säure setzt ab Tiefe 1 `0x100000`, Wasser je Tiefe `0x8000`, `0x10000`, `0x20000`, `0x1000000`.
- Eis: eine Zelle mit Eis lädt das Original mit Pegel + 5 (A13 `(32,45)`, A14). Die Höhentabelle `0x52f1e4` gibt für 5 bis 9 dieselben Höhen wie für 0 bis 4, gezeichnet und begangen wird also gleich. Für die Zellbits zählen die höheren Pegel: auch unter ebenem Eis liegt tieferer Boden (`0x200000`), Wasser daneben ist am tiefsten. Wasser gibt es trotzdem nur, wo die Karte selbst eine Ecke absenkt (`0x4724c0`).
- Trockene Höhenstufen sperren nicht.
- Basis: ein Kreuz aus fünf Zellen.
- Hindernisse: `elements/<Modell>.m` gibt je Zelle ein Zeichen (`H`, `L`, `X`, `T`, `x`), mit dem Objekt gedreht. Die erste Zelle der Maske ist wie bei den gezeichneten Teilen `(min + 50) / 200` je Achse, nicht die Zelle des Objekts. Animierte Klassen nehmen Modell und Maske ihres Standbilds (`0x4a6900`): die Lampe `SPOT3` hat so den Rohrbogen aus `lh3.m`. Ohne Datei zählen die gezeichneten Teile des platzierten Modells (ohne `box`): besetzt sind die Zellen `(min + 50) / 200` bis `(max - 50) / 200` je Achse (`0x45e7e0`). Ein Teil, der dünner ist, belegt nichts, etwa das Ende eines Luftrohrs (`air_endl`). `19still` und `18still` (die Gebläse) haben dort einen eigenen Zweig je Drehung, er schreibt aber nur in eine Byte-Karte (`0xd19b08`), die nichts liest: ihre hohen Zellen kommen wie bei jedem Hindernis aus der Höhenkarte (ROB-6163). Geprüft an allen 16 Missionen von Red Star (ROB-6192): hohe Wand, Rohrbogen, Wasser, Säure, tieferer Boden, fest und zu hoch für den Düsenrucksack gleichen beim Missionsstart auf jeder Zelle innerhalb des Rands dem laufenden Original, belegt ebenso, wo kein Roboter steht. Nicht nachgebaut: die Flüssigkeits- und Höhenbits auf den Randzellen, das Bit `0x2` auf den Basen und die Bits `0x400` und `0x800` bei Robotern.
- Rohrbögen (`0x40`) und tieferer Boden (`0x200000`) sperren einen schrägen Schritt daran vorbei nicht.

**Masken** (Konstruktoren der Beinklassen, zugeordnet über `Class=` in `reflux.ini`):

| Beine | Maske | Kommt durch |
|---|---|---|
| `Legs0`, `3`, `4`, `7`, `8`, `9`, `11`, `12`, `15`, `16` (2 Beine, Kette, Räder und andere) | `0x1938001` | trockenen Boden |
| `Legs1` (4 Beine) | `0x1920001` | Wasser bis Tiefe 2 |
| `Legs2` (Känguru) | `0x1930021` | flaches Wasser |
| `Legs5` (Amphibie), `13` (Luftkissen) | `0x900001` | jedes Wasser |
| `Legs6` (Propeller), `14` (Antigrav) | `0x2400000` | alles außer Robos und Rand |
| `Legs10` (Düsenrucksack) | `0xb538000` | Rohre und andere besetzte Zellen, keine hohen Hindernisse, kein Wasser, keine Säure |

**Sonderbewegungen** (Werksfunktion `0x442560`, je Beinklasse eine Klasse mit eigener Zeigertabelle; ROB-5497). Gebaut in `path.cpp` (`Reach`) und `World::step`.

Belegt (aus `rr_soft.exe` gelesen):

- **Känguru** (Suche `0x4def00`, Kopie der Basissuche `0x4d5180`): 16 statt 8 Nachbarn (Tabelle `0x530cb0`). Dazu kommen die geraden Sprünge `(0,-2) (0,2) (-2,0) (2,0) (0,-3) (0,3) (-3,0) (3,0)`. Ein Sprung braucht eine freie Startzelle und eine freie Zielzelle, die Zellen dazwischen werden nicht gegen die Maske geprüft (Wasser, Säure und Rohre überspringt es), aber keine davon darf das Bit `0x20` tragen (hohe Wand oder Tunnel). Kosten, Bewertung, Halde und Begradigen wie bei den Schritten; die Rückleseläufe (`0x4deaac`, `0x4de22c`, `0x4ddce8`) fragen jeden Sprung mit derselben Regel.
- **Känguru im Lauf** (`0x44d4b0`, Fragefunktion der Beine): ein Sprung ist offen, wenn keine Zelle dazwischen `0x20` trägt und die Zielzelle die Maske besteht. Die Startzelle wird dabei nicht mehr geprüft.
- **Schritt des Kängurus** (`0x44ce70`, `0x44d190`): jeder Schritt, auch der auf die Nachbarzelle, dauert `kangaroo_frame_count` = 129 Takte. Nur in den Takten `kangaroo_start` = 67 bis `kangaroo_end` - 1 = 92 bewegt sich der Robo, mit Weg zum Ziel durch 26 je Takt, also zielgenau. Die Startzelle bleibt bis Takt 67 besetzt (`0x44d2d0`, `0x44d3b0`), danach nur die Zielzelle.
- **Geräusche der Beine** (ROB-6131): keine, auch das Känguru springt im Original stumm, die Engine spielt deshalb nichts. `Legs_Kangaroo::step` ruft im Takt `kangaroo_sound_start_frame` = 10 zwar `Sound::play` (`0x51b860`) mit der ID `0x46`, aber nur ohne `disable_legs_sounds` (`0xa8a064`), und das steht in `adjust.ini` auf 1 (GOG und CD; am Orakel zur Laufzeit gelesen). Auch ohne den Schalter bliebe es still: der Lader beim Spielstart (`0x51c6f0`) füllt die ID `0x46` nie, ebenso wenig die des Teleporters (`0x44`, `0x45`) und des Propellers (`0x49`, `0x4a`), und `Sound::play` tut bei leerem Platz nichts. `wav\kangaroo.wav` liegt zwar in `wav.pak`, ihr Name steht aber in keiner Exe. Nicht mit dem Ohr geprüft: das Orakel läuft ohne Ton.
- **Teleporter** (Suche `0x4d7a90`, Tabelle `0x530d30`, dieselben 16 Nachbarn): ein Sprung braucht nur eine freie Zielzelle, weder Start noch Zwischenzellen werden geprüft (die Frage `0x449e84` der Basisklasse prüft bei gerader Strecke nur das Ziel). Hohe Wände halten ihn nicht auf.
- **Schritt des Teleporters** (`0x44df00`, `0x44e260`, `0x44e300`): jeder Schritt dauert 180 Takte. Start- und Zielzelle sind von Beginn an besetzt. Bis Takt 90 bleibt der Robo stehen, dann steht er auf der Mitte der Zielzelle, bis 180 bleibt er gesperrt (`teleport_locked`). Ausblenden und Einblenden über das Alpha des Robos (`+0x3a4`) sind nur Bild.
- **Düsenrucksack** (`0x44e8f0`): Maske, dazu `max_jetpack_obstacle_height < Höhenkarte[x*4+2, y*4+2]`. Der Wert ist in `adjust.ini` 0, die Höhenkarte `0x53df80` beginnt bei 0 und wird nur kleiner (Hindernisse schreiben mit Minimum, Tore 0 oder -200). Die Prüfung sperrt also nie, die Maske `0xb538000` entscheidet allein. Sonst unterscheidet er sich durch die Flughöhe (nächster Punkt).
- **Flughöhe des Düsenrucksacks** (`0x44e530`, `0x44e320`, ROB-6022): im Stand `jetpack_height` = 100 über dem Boden, auf einer Zelle mit festem Hindernis (`0x800000`) über dessen Höhe. Mit jedem Schritt gilt das höhere aus Zielzelle, Hindernis unter dem Robo und Höhe 0 (`jetpack_fly_height`). Er steigt und sinkt 5 je Takt, bis weniger oder genau 5 fehlen, über ebenem Boden hängt er also bei 95. Die Animation der Beine läuft dabei immer, ein Bild je Takt, 60 Bilder.
- **Ein Schritt wartet auf die Höhe** (`0x44e470`, ROB-6039): der Robo kommt nur voran, solange er höchstens 5 von der Zielhöhe des Schritts entfernt ist. Das Ziel setzt der Beginn des Schritts (`0x44e320`), geklettert wird im selben Takt vor dem Weiterkommen. Am Orakel in A1 belegt: wird die Höhe im Lauf auf 0 gesetzt, steht der Robo, bis er wieder bei 95 ist, und läuft im selben Takt weiter.
- **Höhe über 200 sperrt ihn** (`0x45ae20`): beim Laden bekommt eine Zelle das Bit `0x8000000`, wenn eines ihrer neun inneren Viertel (1 bis 3 je Achse) über 200 reicht und keine Maske `L` (`0x10000000`) gesetzt hat. Dieselbe Zelle wird zur hohen Wand (`0x20`, für das Känguru), wenn eines der neun Viertel zugleich unter 400 reicht (zweite Karte `0x63df80` mit der tiefsten Fläche je Viertel; `tunnel_threshold` = -200 und `tunnel_threshold2` = -400 in `adjust.ini`, oben ist negativ). Ein Hindernis, das ganz über 400 hängt, ist also keine Wand (ROB-6163).
- **Höhenkarte** (`0x53df80`, 4 x 4 Werte je Zelle, `0x4f3950`, `0x4f34a0`): die Ecken jedes Dreiecks in ganzen Vierteln (`x * 0.02` gerundet) und ganzen Höheneinheiten, dann zeilenweise von der ersten zur letzten Zeile. x und Höhe laufen entlang der Kanten in 16.16 und werden gegen 0 abgeschnitten, die lange Kante wird durch eine Zeile mehr geteilt, als sie hat. So gebaut gleicht die Karte der Engine in A1 und A3 dem laufenden Original in allen 26896 gelesenen Vierteln, die Bits `0x8000000` in A1 und A2 in allen Zellen.
- **Flamme** (`0x44e7d0`, Tabelleneintrag `+0x64` der Beinklasse, gerufen aus `0x43e7c0`): nur `Legs_JetPack` hat ihn, das Jet Car und alle anderen haben eine leere Funktion. `effect/jetflame.msh` in Größe 1, verodert in voller Helligkeit, sobald der Robo höher als 10 ist (`jetpack_min_flame_level` = -10). Der tiefste Punkt liegt `jetpack_flame_level` = 130 unter dem Ursprung des Beinmodells, dessen tiefster Punkt im aktuellen Bild eingerechnet. Sie dreht nicht mit (`jetfire_displacement` = 0) und wechselt mit jedem Bild zwischen `effect/jetpack/jet0000` bis `jet0003`. Sie besteht aus zwei gekreuzten Vierecken. Am Orakel (`scenarios/jetpack.txt`) zeichnet das Original beide in allen 17 Blickrichtungen (je 4 Dreiecke mit Flags `0x20100`), abgewandte fallen also nicht weg. Aus der Anfangsrichtung (128) stimmen Bild der Engine und Original in Form, Farbe und Bildfolge überein. **Vermutet:** `Model::drawLit` (`0x4224f0`) lässt die Flächen durch, weil die Normalen dieses Modells null sind; nicht geprüft.

Vermutet:

- Die Zuordnung der Globalen `0xa89ff4` bis `0xa8a00c` zu den Schlüsseln `kangaroo_*` folgt der Reihenfolge in `adjust.ini` und passt zum Code (Schallzeitpunkt 10, Staub 96, Weg 67 bis 93); die Lader wurden nicht einzeln gelesen. Die Zahlen 90 und 180 des Teleporters stehen als Festwerte im Code.
- Die Wegsuche des Teleporters liest ihren Weg wie die Basissuche zurück (`0x4d751c` gleicht ihr bis auf die 16 Nachbarn).
- Das Begradigen eines Kängurus verlangt, dass beide neuen Züge offen sind (`0x4ddce8`, ähnlich gelesen, nicht Zeile für Zeile verglichen).

Abweichungen der Engine: Wird ein Känguru oder Teleporter mitten im Schritt gestoppt (neuer Befehl), endet der Schritt sofort auf der Zielzelle, das Original macht ihn vermutlich fertig. Die Neusuche 60 Takte nach einem Befehl wartet bis zum Ende des Schritts. Der Teleporter hat kein Alpha. Ein Känguru, das mitten im Schritt gestoppt wird, wirft keinen Staub. Hindernisse ohne Datei `.m` tragen kein Bit `0x20` (Lücke, siehe oben), das Känguru springt also auch über hohe Hindernisse, die nur als Modell vorliegen.

**Wegsuche** (`npath.cpp`): Suche von beiden Enden, acht Richtungen (Känguru und Teleporter 16, siehe oben), Bewertung Schritte plus Manhattan-Abstand, Halde mit höchstens 2000 Einträgen, danach werden Zickzacks begradigt. Die Reihenfolge der Richtungen und gleicher Einträge entscheidet zwischen gleich langen Wegen.

**Gerade** (`0x417230`). Treffen sich beide Suchen, lässt sich der Weg dazwischen aber nicht zurücklesen, läuft der Robo eine Bresenham-Gerade zum Ziel bis vor die erste besetzte Zelle. Gefragt wird nur nach dem Bit „besetzt“, nicht nach der Maske. Ist das Ziel abgeschnitten (eine Suche läuft leer), gibt es keinen Weg und auch keine Gerade.

**Befehl.** Ist die Zielzelle besetzt, gilt die nächste freie im Umkreis (`seek_if_occupied_range`). Findet sich zu ihr kein Weg, wird nur noch in weiteren Ringen gesucht. Die Suche des Spielerbefehls übersieht Robos, und 60 Takte später wird der Weg einmal neu gesucht.

**Schritt.** Je Takt dreht der Robo um höchstens `TurnSpeed` (256 = Vollkreis), läuft erst, wenn die Richtung auf 1 stimmt, und kommt `WalkSpeed` weit, im Wasser halb so weit. Der Zielwinkel wird gerundet, mit 1/pi = 0,31831015504887655. Angekommen ist er, wenn der Abstand zum Quadrat unter 50 ist. Nach sechs Zellen wird neu gesucht, wieder ohne Rücksicht auf Robos.

**Robos im Weg.** Ein Robo besetzt beim Schritt Start, Ecke und Ziel. Hinter einem laufenden wartet er bis zu 200 Takte (`angry_when_see_moving`), sonst sucht er einen Weg um die Robos herum. Nur diese Suche beachtet Robos (am Maschinencode von `0x449940` geprüft). Steht einer auf dem Ziel, endet der Weg daneben.

**Platz machen** (`0x44b910`, „Making available point“). Ist der Umweg um mehr als 3 Zellen länger als der Rest des alten Wegs (`assume_better_route_param`) oder gibt es keinen, bittet der Robo den stehenden eigenen auf der nächsten Zelle zur Seite. Der nimmt die erste freie Zelle oben, unten, links oder rechts. Nicht in Frage kommen die Zelle des Bittenden und bei schrägem Schritt die beiden Ecken. Ist keine frei, bittet er selbst einen eigenen Nachbarn und rückt nach. Macht niemand Platz und gibt es keinen Umweg, bleibt der Robo stehen. Wer Platz gemacht hat, geht nach 120 Takten im Stand zurück (`initial_return_timeout` 150, `try_return_below` 30), solange seine alte Zelle frei und benachbart ist, und gibt nach weiteren 30 Takten auf.

**Fertiger Robo.** Er erscheint auf einer der 16 Zellen im Abstand zwei um die Basis, gezogen mit `z = (z * 0x33161 + 0x427) & 0xffff`, `z & 15`. Ist sie besetzt, zieht er im nächsten Takt neu. Er läuft nicht von selbst los.

## Roboter im Bild (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

Umgesetzt in `engine/game/mission.cpp`.

**Aufbau (belegt am Bild).** Die Beine stehen am Ort des Robos, die Waffe (erstes Animationsbild) sitzt auf der ersten höchsten Ecke der `.msh` der Beine, so wie das jeweilige Animationsbild sie bewegt, dazu `PivotZ` beider Teile. Die Matrix eines Objekts in der `.msh` ist seine Lage im Editor, ein Eckpunkt geht durch ihre Umkehrung in das Objekt: je Zeile durch das Quadrat ihrer Länge. Länger als 1 sind Zeilen bei den 4 Beinen (bis 1,68) und beim Boden des Würfels (0,81); die Engine hatte bis ROB-5498 mit der Länge malgenommen und die 4 Beine zu hoch gezeichnet (am Orakel belegt). Wie bei den Strudeln werden x und y vertauscht und jedes Modell auf seinen tiefsten Punkt gestellt, dann dreht es um (Blickrichtung + 128) * 2 pi / 256. Die Farbe des Spielers steckt in den Texturen der Teile (eigene rot, Gegner grün). `LoadScale`, `PivotZ`, `ShopLoopBegin` und `ShopLoopEnd` kommen aus `reflux.ini`.

**Höhe (belegt am Speicher).** Alle Robos von A1 haben z = -10, das z der Exe zeigt nach unten: sie stehen 10 über dem Boden. Ohne diese 10 lag das Bild um 4 Pixel daneben.

**Licht (aus der Exe).** Das Licht des Bodens unter dem Robo (bilinear aus den Ecken der Zelle) mal `robot_static_light_mult` (0,7) plus `robot_ambient` (10), eine Farbe für den ganzen Robo. Dazu addiert das Original farbiges Licht aus sechs Richtungen für Schüsse und Explosionen (siehe „Kämpfen im Bild“). Einen Schatten wirft ein Robo nicht: der Boden um ihn ist mit und ohne Robo gleich.

**Animation (belegt, 257 Zeilen des Protokolls).** Gezählt wird in halben Bildern: ein Takt Laufen zählt 2, ein Takt, der die Richtung ändert, 1. Das Bild ist die aufgerundete Hälfte. Nach dem ersten Durchlauf wiederholt sich `ShopLoopBegin` bis `ShopLoopEnd - 1`. Im Stehen bleibt das Bild stehen, der nächste Befehl zählt dort weiter.

**Erscheinen (aus der Exe, am Orakel gemessen).** 768 ms lang nach seiner Erzeugung (Zeitstempel bei Robo+0x250, abgefragt ab `0x43d853`) ist ein Robo nur ein Leuchten: seine Farbe wird wie beim Strudel mit dem Bild verodert (`0x4e5d60`), in 16 Stufen der Palette, ohne den Tiefenpuffer zu beschreiben. Die Stufe kommt aus dem Alpha `a` des Zeichenaufrufs und ist `a >> 5`, ab 128 plus 8, also 0 bis 3 und dann 12 bis 15. Gezählt wird `t` = Millisekunden / 8:

| `t` | Bild |
|---|---|
| 0 bis 31 | der Robo mit seinen Texturen, `a = 8t` |
| 32 bis 63 | der Robo voll, darüber noch einmal alle seine Flächen mit der Textur, die zuletzt gebunden war (die der letzten Fläche der Waffe), `a = 8 (t - 32)` |
| 64 bis 95 | nur noch diese zweite Lage, `a = 760 - 8t` |
| ab 96 | der Robo, wie ihn der Boden beleuchtet |

Das Leuchten ist nur Bild (ROB-5977): ein gebauter Robo läuft, feuert und klappt sofort auf. `Robot::tick` (`0x439f80`) fragt den Zeitstempel nicht, die Spiellogik liest ihn nirgends. Der frühe Ausstieg bei `0x439fc5` gilt dem Zähler bei Robo+0x3a0: ein neuer Robo beginnt bei 0 (`0x439c32`), gesetzt wird er beim Einfrieren (`0x493a5a` mit `freeze_timeout`, `0x495cb3` mit `nitro_timeout`, je 600 Takte, siehe „Nitrogrenade“). Am Orakel gemessen: ein gleich nach dem Bau befehligter 2-Bein-Robo läuft 31 Bilder (516 ms) nach seiner Erzeugung los; ein Würfel (`scenarios/cube.txt`, die Zelle nördlich vorher mit `copy 8a19bc 8a09bc` geräumt) zählt vom ersten Bild an herunter.

Ein eigenes Modell gibt es dabei nicht. Der Zähler bei Robo+0x3a5 gehört zum Würfel-Chassis (siehe „Würfel-Chassis“). Abgewandte Flächen gibt das Original nicht an den Rasterizer, geprüft mit der Flächennormale gegen eine Blickrichtung je Modell. Bei deckendem Zeichnen fällt das nicht auf, beim Verodern schon, deshalb sortiert die Engine sie für diesen Effekt aus.

**Vergleich Erscheinen** (`scenarios/appear.txt` gegen `appear-1` bis `appear-4` aus `tests/test_mission.cpp`, Ausschnitt 88 x 118 um den Robo): Ort, Umriss, Farben und Verlauf stimmen. Bei 213 ms weichen die Pixel im Mittel um 13 von 255 ab (vor ROB-5436, mit gespiegeltem v, um 21). Ohne Versatz und Farbstich; 293, 480 und 720 ms sind seither nicht neu gemessen. Die große Zahl kommt aus der Texelwahl (siehe „Missionsansicht“): beim Verodern mehrerer Lagen ändert jeder andere Texel Bits. Weitere Unterschiede: die Engine zählt in Spieltakten zu 27 ms statt je Bild in Schritten von 8 ms, und die Startrobos aus `.ir` erscheinen ohne den Effekt (die Exe unterscheidet hier nicht, ob man ihn beim Laden je sieht, ist nicht gemessen).

**Vergleich** (`scenarios/robots.txt`, Aufnahmen `07-built`, `10-walked`, `12-enemy` gegen `robots-built`, `robots-walked`, `robots-enemy` aus `tests/test_mission.cpp`): die Robos liegen ohne Versatz auf denen des Originals, beim gelaufenen Robo weichen die unteren Beine im Mittel um 1,9 von 255 ab. Beide Renderer liefern dieselben Bilder.

Unterschiede:

- Die Höhe ist fest 10. Ob sie im Wasser dem Boden folgt, ist nicht gemessen.
- Einzelne Texel weichen ab wie im übrigen Bild (ganzzahlige u und v der Modelle, siehe „Missionsansicht“).

## Würfel-Chassis (Legs_Cube, ROB-5498)

`Legs15` (Typ `0xd7`, `Class=Legs_Cube`, `PartFile=cube02`) rollt als Würfel und klappt im Stehen auf. Gebaut in `world.cpp` (`World::transform`, `walk`, `mark`), `combat.cpp` und `mission.cpp`. Keine Mission der Roten baut ihn, gebraucht wird er erst ab Mission 11.

Belegt (aus `rr_soft.exe` GOG 1.08 gelesen, Zeiten und Bilder am Orakel gemessen):

- **Zähler** bei Robo+0x3a5: 30 gefaltet, 0 offen. Ein neuer Robo beginnt bei 30 (`0x439b2d`).
- **Auslöser** (`0x44c790`, je Takt): Hat der Robo einen Weg (Wegindex bei Beine+0x6c nicht -1), ist das Ziel 30, sonst 0, und der Zähler geht je Takt um 1 darauf zu. Mit dem Aufklappen beginnt er nur, wenn die vier Zellen oben, unten, links und rechts frei sind. Am Basisrand von A1 bleibt er deshalb gefaltet. Das Erscheinen hält ihn nicht auf: ein neuer Würfel mit Platz klappt schon im Bild seiner Erzeugung auf.
- **Zellen** (`0x44cce0`, `0x44cac0`): Solange der Zähler nicht 30 ist, belegt er auch die vier Nachbarzellen.
- **Rollen** (`0x44c990`, `0x44c5e0`): erst bei Zähler 30. Je Zelle 30 Takte gleichmäßig von Mitte zu Mitte, ohne `WalkSpeed` und `TurnSpeed`, danach liegt er `initial_cubek_timeout` = 90 Takte. Das Beinbild ist der Takt des Rollens. Am Ende wirbelt Staub auf (siehe „Staub beim Landen“).
- **Blickrichtung**: Der Schritt setzt sie sofort, aber von -y aus gezählt (N 0, O 64, S 128, W 192, jede Schräge `0x21`), während Läufer von +x aus zählen. Der Kopf eines Würfels steht deshalb eine Vierteldrehung neben der Rollrichtung.
- **Feuer** (`0x444690`): nur bei Zähler 0.
- **Als Ziel** (`0x444a00`): Die Köpfe suchen sich keinen Würfel aus, dessen Zähler nicht 0 ist. Die Frage „darf angreifen“ (`0x4453f0`) prüft den Zähler nicht.
- **Schaden** (`0x43faf0`): Bei Zähler 30 nimmt er von Schüssen, Wellen der Basen, Öl, Säure und Geworfenem nichts. Auch ein sich schließendes Tor nicht (`0x4a96b1`, Slot `0x1c`). Nur seine Mine und die Atombombe (`0x43fe20`, 10000000 und 10000) treffen ihn. Die schonende Druckwelle setzt auch ihn auf 10 Punkte (`0x49eae2`, ohne Frage nach dem Zähler; ROB-5975).
- **Bild** (`0x43d946` bis `0x43e53c`): Bei Zähler 0 bis 29 sind die Beine `robots/cube.msh` mit dem Bild `29 - Zähler` aus `cube_ex.msa` (`LoadScale` 0,78 wie das Chassis), bei 30 das Modell `cube02`. Die Waffe fehlt bei 30, sonst ist sie um den Ursprung ihres Modells auf `1 - Zähler / 30` verkleinert (`0x42bf50`) und sitzt auf der Höhe des Robos, nicht auf den Beinen.

**Vergleich** (`scenarios/cube.txt`, A1 mit umgebogenem Beintyp; Engine mit einer vorübergehenden Änderung in A1 an derselben Stelle und mit derselben Kamera): Zeiten (30 Takte zum Falten und Klappen, 30 je Zelle, 90 Ruhe, Aufklappen ab dem Takt der Ankunft) wie im Original. Umriss, Lage und Waffe des offenen und halb offenen Würfels liegen übereinander. Beide Renderer liefern dieselben Bilder (`mission_a11_draws_the_cube_unfolding`).

Abweichungen der Engine:

- Die Seitenplatten und die vordere Platte des offenen Würfels liegen bis zu 1 Pixel anders als im Original. Bild 30 der Animation passt an den Seiten etwas besser, der Code zeichnet aber `29 - Zähler`; Ursache nicht gefunden.
- Wird er mitten im Rollen neu befehligt, endet die Rolle sofort auf der Zielzelle, wie bei Känguru und Teleporter.

## Staub beim Landen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

- **Auslöser**: am Ende jeder Rolle des Würfels (`0x44c5e0`, am Ort des Robos, Maßstab 1) und beim Känguru im Takt `kangaroo_dust_start_frame` = 96 des Schritts (`0x44ce70`, `kangaroo_center_disp` = 20 in Blickrichtung voraus, Maßstab `kangaroo_dust_scale` = 0,6).
- **Form** (`0x4f4da0`): vier Quads um den Punkt, nach -x, +x, -y und +y, die Blickrichtung dreht sie nicht. Jedes steigt nach außen an: innen `dust1_min_dist` 20 weit und 5 über dem Standpunkt (`dust1_min_level`, nicht skaliert), außen `dust1_max_dist` 200 weit und 50 hoch (`dust1_max_level`), zu jeder Seite `dust1_width` 200. Die erste Ecke des zweiten Quads wird zweimal mit dem Maßstab multipliziert (Fehler im Original, in der Engine nachgebaut; sichtbar nur beim Känguru).
- **Bild** (`0x4f5290`): die erste animierte Textur, die das Spiel anmeldet, ist `ANI-SMOKE` von `AIR-SMOK` (`elemtxt/dymek/s1` bis `s26`). Je Takt zwei Bilder weiter, der erste Schritt schon im Takt des Aufsetzens: zu sehen sind `s3` bis `s25` in 12 Takten.
- **Farbe**: verodert (`0x20100`). Das Original tönt mit Bodenlicht mal `dust_intensity`; im Software-Renderer zählt davon nur das Alpha (voll), die Engine zeichnet die Textur ungetönt.

**Vergleich** (`scenarios/dust.txt`): die Ecken der Engine treffen mit angepasster Kamera die am Original mit `tris` mitgeschriebenen auf 0,04 Pixel (Würfel) und 0,07 Pixel (Känguru), das Bild des Würfels stimmt in Form und Helligkeit überein. Test: `mission_a11_draws_the_dust_of_a_cube`.

Abweichung: `s25` ist nur halb so groß wie `s1`, mit dessen Texturkoordinaten das Original alle Bilder zeichnet. Was es im letzten Takt daraus macht, ist nicht geprüft; die Engine spannt das ganze Bild auf.

## Auswählen und befehlen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

Umgesetzt in `engine/game/command.cpp`.

**Klick.** Über einem Robo wirkt er beim Drücken (`weird_mouse_behavior`), sonst beim Loslassen. Ein Klick auf einen Robo wählt ihn allein aus, mit Strg kommt ein eigener dazu oder wird abgewählt. Ein Gegner lässt sich zum Ansehen auswählen. Die rechte Taste wählt alles ab.

**Rahmen.** Er entsteht erst, wenn die Maus gedrückt mehr als 60 Pixel weit weg ist (`click_tollerancy`, am Original: 40 Pixel ergeben keinen). Er wählt alle eigenen Robos, deren Kasten er überlappt, mit Strg zusätzlich zu den schon gewählten. Bei mehreren Treffern eines Klicks gilt der neueste Robo.

**Kasten des Robos.** Ein Quadrat um die projizierte Mitte, halbe Seite so groß wie 100 Einheiten in dieser Entfernung. Am Original gemessen: Spalten 262 bis 376, Zeilen 282 bis 396. Die Engine zieht von ihrer Mitte 1 Pixel in x und 0,5 in y ab, das ist **angepasst**, nicht gelesen.

**Anzeige.** Jeder eigene Robo hat Eckklammern in der Farbe des Spielers (`BoundColor` in `reflux.ini`), Länge ein Achtel der Breite, mindestens 4. Ein ausgewählter hat dazu darüber in einem schwarzen Rahmen den Lebensbalken (`FillColor`; der Rahmen liegt auf seiner letzten Spalte), darunter in Gelb die restliche Nachladezeit (`show_reload_counter`, nur solange der Kopf lädt) und ein zweites Klammerpaar innen. Der Rahmen ist weiß.

**Zeiger.** `effect/mouse1.pcx` ohne Auswahl, `mouse2` mit, `mouse4` und `mouse3` dasselbe über einem Gegner. Die Spitze liegt 2 Pixel innerhalb der Ecke, x ist auf gerade Spalten gerundet.

**Befehl.** Ein Klick auf den Boden schickt alle ausgewählten eigenen Robos zur getroffenen Zelle (Befehl `0x16`), die äußerste Zellenreihe zählt nicht.

**Klickmarke.** Ein Ring auf der Zielzelle (`effect/click_g.3df`, auf und neben der Basis eines Gegners `click_r`), der 5 Bilder lang wächst und verblasst (`click_mark_*` in `adjust.ini`). Größe und Lage sind am Bild verglichen (erstes Bild nach dem Klick: Spalten 152 bis 201 gegen 152 bis 202). **Angenommen:** er wird zum Bild addiert.

**Gruppen.** Umschalt und eine Ziffer von 1 bis 6 speichert die ausgewählten eigenen Robos (ohne Auswahl wird die Gruppe leer), die Ziffer allein wählt sie wieder aus, und die Kamera fliegt zur Mitte ihrer Zellen. Blickrichtung, Neigung und Höhe bleiben.

**Vergleich** (`scenarios/select.txt`, Aufnahmen `09-selected`, `10-mark1`, `16-drag-long`, `19-recalled` gegen `select-*` aus `tests/test_mission.cpp`): der Zeiger ist pixelgleich, der weiße Rahmen auch (1259 Pixel). Bei den roten Klammern weichen 0 bis 4 Pixel ab. Der Lebensbalken in `09-selected` ist pixelgleich (nachgemessen mit ROB-5448).

**Antworttöne** (belegt aus der Exe). Klick auf einen eigenen Robo oder, ohne eigene Auswahl, auf einen Gegner: `wav/click.wav` (Ereignis 99). Befehl auf den Boden: `wav/go-there.wav` (0x19), auf und neben der Basis eines Gegners `wav/set-enmy.wav` (0x18), ebenso der Angriffsklick auf einen Gegner. Rechte Taste mit Auswahl: `click.wav`. Der Klick auf die kleine Karte bleibt stumm.

## Kleine Karte, Hinweise und Meldungen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `engine/game/minimap.cpp`, `command.cpp` und `shop.cpp`.

**Bild** (`0x4730e0`, `0x4735f0`). Eine Textur von 128 x 128, einmal beim Start der Mission gemalt: Grund `map_color`, ab Texel (3, 3) (`map_frame`) ein roter Rahmen in Kartengröße, darin in `on_map_color` jede Zelle mit `(Flags & 0x13) == 1`, also ohne den Rand. Die fünf Zellen unter einer Basis bleiben am Bild des Originals leer (**angenommen:** die Textur entsteht, bevor die Basen ihre Zellen belegen). Das Viereck ist `Breite * 200 * map_scale / 150` Pixel in jede Richtung von der Mitte groß, die Mitte liegt bei (`map_disp_x` - Breite / 2 * 200 / 128, `map_disp_y` + Höhe / 2 * 200 / 128), in A1 bei (582, 71). Es dreht sich mit der Kamera, vorne ist oben, und läuft durch denselben Zeilenfüller wie die 3D-Ansicht. Die drei Farben sind die am Bild gemessenen.

**Marken** (`0x473a10`), in Pixeln der Karte bei 150 Einheiten je Pixel: je Robo ein 2 x 2 großer Punkt in `FillColor`, darüber je Basis ein 5 x 5 großes Kreuz ohne Ecken (`bases_blink=2`, `on_map_base_size=2`), das in 64 Bildern einmal von der Spielerfarbe nach Weiß und zurück pulst, dazu ein gelbes Quadrat von 13 Pixeln um den Ort der Kamera. Die Rechteckfüllung des Originals (`0x410470`) verliert bei gerader Startspalte und ungerader Breite die letzte Spalte, deshalb sind die Kreuze links breiter als rechts. Die Engine macht das nach.

**Maus** (`0x473ef0`). Zählt, was innerhalb der Karte liegt, nicht der Rand der Textur. Die linke Taste schickt die ausgewählten Robos beim Drücken zur Zelle (mit Klickmarke, ohne Ton), die rechte setzt die Kamera dorthin und lässt die Auswahl stehen. Das Original führt die Kamera auch mit, solange die rechte Taste gehalten wird; die Engine springt nur einmal, ihr fehlt das Ereignis für das Loslassen.

**Name des Robos** (`0x4747f0`). Liegt der Zeiger 750 ms (`pointed_timeout`) über demselben Robo, steht an der Zeigerspitze Waffe und Chassis („MG + 2-Bein A“, `lang.ini` 100 + Waffe und 200 + Chassis), nach links geschoben, wenn er sonst aus dem Bild liefe. Ein Booster des Robos steht dahinter.

**Meldung beim Speichern.** Umschalt und Ziffer mit ausgewählten eigenen Robos: „Gruppe 1 gespeichert. Drücken Sie 1, um sie aufzurufen.“ (`lang.ini` 19) in der Meldungszeile, mit `window.wav`.

**Hinweiszeile** unten („TIP“ blinkt im Sekundentakt): ab dem Start 600 (Bauen mit Space), im ersten Baubildschirm 602, im zweiten 605, nach dem ersten Schließen 604 (Rechtsklick auf die Karte), bis die nächste Maustaste fällt.

**Vergleich** (`scenarios/select.txt`, Aufnahmen `08-over` und `18-grouped` gegen `select-08-over` und `select-18-grouped`): Name, Meldung und Hinweis stehen an derselben Stelle. Auf der kleinen Karte weichen 30 von 3721 Pixeln ab, alle an Texelkanten.

## Statusmeldungen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel belegt)

Umgesetzt in `Mission::announce` (`engine/game/shop.cpp`), ROB-5503; 16 und 17 in `Mission::advance_effects`.

**Meldungszeile** (`0x4ea010`). Bis zu fünf Zeilen oben links, die älteste zuerst; eine sechste schiebt die erste hinaus. Die erste geht `game_console_timeout` (5000 ms) nach der letzten neuen Zeile, danach alle `game_console_timeout2` (1000 ms) die nächste. Jede neue Zeile spielt `window.wav`. Die Texte holt die Exe aus ihrer Tabelle bei `0xc1d9a8` (ein Zeiger je Nummer aus `lang.ini`).

| `lang.ini` | Ereignis | Stelle | Ton |
|---|---|---|---|
| 10, 11, 12, 13 | ein eigener Robo nimmt den Speed-, Waffen-, Verteidigungs- oder Intelligenzbonus | `0x492160` | kein `window.wav`; `boostspd`, `boostwpn`, `boostdef` am Ort des Robos, auch bei fremden Robos; Intelligenz stumm |
| 15 | ein eigener Robo ist zerstört | `0x4400a4` | `window.wav` |
| 16 | die eigene Basis verliert eine Stufe | `0x41e23c` | `window.wav` |
| 17 | die eigene Basis ist zerstört | `0x41e23c` | `window.wav` |
| 18 | die eigene Basis wird getroffen | `0x41e23c` | `alarm2.wav`, nach `alarm_sound_delay` (35) Takten noch einmal |

- **„Basis wird angegriffen!“** kommt nur, wenn seit der letzten Warnung mehr als `bua_timeout` (1800) Takte vergangen sind. Der Takt ist der Zähler `0xa7df64`, den `0x41e140` erhöht; er beginnt beim Programmstart bei 0 und läuft nur in Missionen, über alle weg. In der ersten Mission nach dem Start warnt darum in den ersten 1800 Takten nichts. Steht die Zeile noch als unterste da, wird sie nicht wiederholt (`0x4e9fb0`), der Alarm ertönt trotzdem. Die Warnung steht vor der Meldung zum Stufenverlust desselben Treffers.
- **Intelligenzbonus:** er bleibt liegen und `0x492160` prüft nicht, ob der Robo ihn schon hat. Solange ein eigener Robo darauf steht, kommt die Zeile in jedem Takt, die fünf Zeilen füllen sich damit.
- **Feindlicher Robo zerstört** (`lang.ini` 14) liest keine Stelle der Exe. Ein zerstörter Robo des Rechners zählt nur im Bericht.

**Am Orakel** (`scenarios/messages.txt`, A1): Ereignisse durch Schreiben in den Speicher ausgelöst (Minenzähler der Basis `0xa7dd00`, Energie `0xa7dd4c`, Stufen `0xa7dd50`, Minenzähler eines Robos `+0x4a4`, Bonusbits seiner Zelle). Alle Zeilen der Tabelle erscheinen wie beschrieben, der Treffer bei Takt 1148 bleibt stumm, der zerstörte Robo des Rechners auch.

## Energieleiste der Basen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `Mission::draw_energy` (`engine/game/shop.cpp`), Vorbild `0x475600`.

Je vorhandener Hauptbasis eine Leiste unten rechts, x 400 bis 619 (`base_status_left`, `base_status_right`), 8 hoch, je Basis 20 über der vorigen Lage: bei einer Basis beginnt sie in Zeile 440. Sie besteht aus `effect/pasek.tga`, grau oben und links, schwarz rechts und unten gerahmt, mit Trennern alle 73 Pixel: drei Energiestufen. Die Marke in der Farbe des Spielers steht um (3 - Stufe) * 73 plus den verlorenen Teil der Stufe (von 73) nach rechts; bei voller Energie steht sie links. Am Bild `06-a1-start` sind Leiste und Marke pixelgleich.

Das Kleeblatt (`draw_koniczynkas`) war am Orakel nicht zu sehen und ist nicht gebaut.

## Hauptbasen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/combat.cpp` und `world.cpp` (ROB-5456). Alles **aus der Exe gelesen**, nichts davon am Orakel nachgemessen.

**Beim Laden** (`0x410d34`) überschreibt das Spiel Energie und Stufen aus der `.lgd`: jede Basis hat `initial_base_energy` (1200) und 3 Stufen. Danach nimmt Mission 5 der Basis des Rechners zwei Stufen, Mission 6 beiden. Mission 16 schaltet die Basis des Rechners ganz ab (sie liegt in der `.lgd` auf derselben Zelle wie die eigene).

**Schaden** (`0x41e23c`, Aufruf über `0x41e230`): jede Basis eines anderen Spielers, deren Mitte in der Ebene näher als `main_base_radius` (220) liegt, verliert `base_damage` (70) Prozent der Feuerkraft, ganzzahlig. Fällt die Energie **unter** 0, geht eine Stufe verloren und die Energie ist wieder voll; mit der dritten ist die Basis zerstört und ihre fünf Zellen sind frei. Die Chain Gun wirkt auf Basen einfach (4 ergibt 2), nicht dreifach wie auf Robos. Raketen und Bolzen prüfen in jedem Flugschritt zuerst die Basen (`0x488e70`), ein Treffer beendet das Geschoss.

**Angriffsbefehl** (`0x478d94`): ein Laufbefehl auf eine Zelle, die höchstens eine Zelle neben der Basis eines anderen Spielers liegt, ruft am Robo "Zelle angreifen" auf (`0x440260`). Er läuft, bis die Mitte der Zelle in Reichweite und in Sicht ist, und schießt dann darauf, bis ein neuer Befehl kommt oder die Basis fort ist.

**Druckwelle** (`disturb.cpp`: `0x49e280`, `0x49e654`, `0x49e870`): eine verlorene Stufe schickt drei Ringe los (Wachstum je Takt 2,0, 1,8, 1,6), die zerstörte Basis vier (dazu 1,4). Der Maßstab beginnt bei `disturber_start_scale` (1) und endet nach `mega_disturber_end_scale` (200). Außenradius ist Maßstab mal 17,15 (größtes x von `effect/disturb.msh`, beim Laden mal 0,1), innen `mega_disturber_kill_range` (120) weniger, verglichen werden die Quadrate. Robos anderer Spieler im Ring bekommen in jedem Takt `mega_disturber_damage` (170) wie einen Treffer. Fremde Basen trifft nur ein Ring (bei einer Stufe der erste, bei der Zerstörung der vierte), einmal mit `blow_up_power` (1100, also 770 Schaden). Der Ring gehört dem Spieler der Basis; in Mission 15 niemandem, in Mission 7 zählt die dritte Basis als Spieler 1 (`0x47bd20`).

**Ende der Mission.** Siehe „Der Computergegner“: eine Basis zu verlieren beendet die Mission noch nicht, solange der Spieler Robos hat.

**Bild und Ton der Sprengung** (ROB-5501, aus der Exe gelesen und am Orakel verglichen, Mission 2, Energie der eigenen Basis per `poke a7dd4c 0`):

- Ring (`0x49ec50`): das flache Netz `effect/disturb.msh`, mit dem Maßstab der Welle vergrößert, 50, 55, 60 und 65 über dem Boden (`mega_disturber_level` -40 und je 10 bis 25 dazu, die Höhen des Originals zählen nach unten). Textur `txt/disturb3.3df` (nicht die der `.txt`), verodert, ohne den Tiefenpuffer zu beschreiben. Alpha `disturber_alpha` (255) mal (1 - zurückgelegter Teil des Wegs von Start bis Ende), Stufe wie beim Erscheinen der Robos.
- Licht: `mega_disturb_color` (rot), Reichweite Maßstab mal `disturber_light_scale` (35), voll bis drei Viertel davon. Es färbt Hindernisse und Robos nach der Richtung ihrer Flächen, den Boden nicht (Orakel: Bildmittel am Boden unverändert).
- Stufe verloren: `wav/expl_bas.wav` (Klang 0x33), drei Ringe, kein Feuer. Die Kamera wackelt 30 Bilder lang: je Bild `earthquake_delta` (2) nach links, rechts oder gar nicht, ohne zurückzukehren (`0x40b7c4`). Bei der eigenen Basis die Meldung 16 aus `lang.ini`.
- Basis zerstört: der Klang zweimal, vier Ringe, fünf Partikelexplosionen bis 50 neben der Mitte (`0x48c2c0`), kein Wackeln, Meldung 17. **Vereinfacht:** die Engine zeigt statt der Partikel zehn Feuerbälle, so breit wie die Wolke am Orakel.

**Feuerball beim Treffer** (ROB-5991, aus der Exe gelesen und am Orakel verglichen; umgesetzt in `World::hit_base` und `Mission::advance_effects`). Die Schadensfunktion `0x41e23c` lässt selbst bei jedem Treffer im Umkreis denselben Feuerball platzen wie ein Treffer am Robo (`0x41e34d` ruft `0x45fe30`: Explosion Typ 7, Größe 60, 70 über der übergebenen Stelle, siehe „Höhe der Feuerbälle“), noch bevor die Energie sinkt. `Shot::tick` (`0x488f7c`) braucht darum keinen eigenen Aufruf. Die Stelle ist der Ort des Geschosses samt seiner Höhe (Rakete, Laser, zielsuchende Rakete, Puls, Eraser), bei Maschinengewehr, Magnet, Buzzer, Druckwellen, Störringen, Atombombe und ablaufender Mine die Basis oder das Ziel am Boden. Nur das Legen einer Mine platzt nicht. Das Kraftfeld schaltet den Feuerball ab (`0xa7dc8c`, `0x4a315c`) und würfelt stattdessen zehnmal mit 1 zu 30 einen bis 100 neben die Basis. Am Orakel (Mission 2, Basis des Rechners per `poke` vor die eigene geholt, `a7ddc0`/`a7ddc4`) an Laserbolzen und an den Raketen des Raketenwerfers gesehen. Ohne Geschoss steht der Ball 70 über dem Boden der Basis.

**Nicht nachgebaut:** die Ausnahmen der Druckwelle durch Forschung und in Mission 6, der halbe Radius in den Missionen B5 und B7. Der Rechnergegner greift bisher nur in den Missionen 2 und 3 Basen an.

## Tasten, Esc-Menü und Optionen (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen, ROB-6657)

Die Tasten liest `0x4046f4` (`WM_KEYDOWN`). Umgesetzt in `engine/game/mission_keys.cpp`, `game.cpp` und `menu_options.cpp`, Szenarien `tools/oracle/scenarios/ingame.txt` und `options.txt`.

| Taste | Adresse | Wirkung |
|---|---|---|
| Esc | `0x4047d5` | Einzelspieler: Briefingraum mit `:do_menu_in_game` aus `common.dlg`, die Mission steht; nach Ende der Mission verlässt Esc sie |
| F1 | `0x404a3b` | Hilfe ein und aus (`lang.ini` ab 810, Paare bis zum Punkt); die Mission läuft weiter |
| P | `0x40491f` | Pause (`0xb9a484` hält `0x479500` an); Kamera und Befehle gehen weiter |
| D | `0x4048a2` | Bild als `ref%05d.tga` in den Programmordner |
| Strg+F1 bis F4 | `0x407130` | Flug der Kamera zur Basis 1 bis 4, wenn sie steht |
| F4 | `0x406ee0` | Kamera halb herum |
| F5 bis F8 | `0x409a18` | gemerkte Kamera holen, mit Umschalt merken (`lang.ini` 20 und 21) |
| F, M, S | `0x4048d1`, `0x4048e2`, `0x4049b9` | Schalter für Filter, Mipmaps und Schatten. Der Software-Renderer setzt sie beim Start auf null (`0x41626e`), sie ändern dort nichts Sichtbares; siehe „Darstellungsoptionen“ |

Hilfe und Pause schwärzen jeden zweiten Bildpunkt ((x+y) gerade, `0x40b28f`); die TIP-Zeile und PAUSE (`lang.ini` 998) liegen darüber. Die Hilfe zeichnet `0x476480` in zwei Spalten: Taste rechtsbündig bei x 180 in Rot, Text ab x 190 in Gelb, Zeilen ab y 40 alle 20.

**Raum in der Mission.** Nur der Roboter antwortet, Esc führt zurück, die Musik der Mission läuft weiter (`0x4d13f2`). `restart_game` (`0x4ccd53`) und `return_to_game` (`0x4ccd9a`) sind die beiden Ausgänge.

**Optionen.** Regler sind die Einträge `~%d` (`0x4cfc80`). Gehalten ändert jede Runde den Wert um 1, links kleiner, rechts größer, 0 bis 100 (`0x4d1e40` bis `0x4d22a8`). Werte: Musik `0xc6c4d0`, Effekte `0xc6c4d4`, Zoom `0xc6c4d8`, Drehen `0xc6c4dc`, Scrollen `0xc6c4e0`; die drei Kamerawerte sind die Geschwindigkeiten aus `adjust.ini` (`0x409d10`). Die Seite für das Bild zeigt im Software-Renderer bis auf Gamma "inaktiv".

**Darstellungsoptionen** (aus `rr_dx5.exe` gelesen, ROB-6719, nicht am laufenden Original verglichen). Nur das Programm für Direct3D hat sie, dort stehen alle drei Schalter am Anfang auf an (`rrumble.ini`, `0x521280`). In der Engine sind sie aus, weil sie das Bild des Software-Renderers zeigt.

- **Tasten:** F `0x4050cc`, M `0x4050dd`, S `0x4051b4`. Bump-Mapping und Scrollmodus lesen auch hier "inaktiv" (`0x4d1630`).
- **Filter** (`0x4b0480`): bilinear statt des nächsten Texels. Mit Mipmaps wird die nächstliegende Stufe genommen und nicht zwischen zweien überblendet.
- **Gamma:** Der Regler steht für 0,5 bis 2,5, also 25 für 1 (`0x4d3770`). Die Tabelle (`0x401000`, in `rr_soft.exe` dieselbe) ist round(255 · (i/255)^(1/Gamma)) und wird beim Laden auf die Texel angewandt, nicht auf das fertige Bild. Das Original braucht darum einen Neustart, die Engine nicht.
- **Schatten der Robos** (`0x43ddb0`, Textur `0x418630`): ein Quadrat von 200 x 200 unter der Mitte, 20 über dem Boden dort (`shd_level`), mit dem Kopf gedreht. Die Textur hat 32 x 32 Texel und zeigt nur die Waffe von oben, in ihrer wahren Größe (`shadow_scale`); jeder Texel ist das Mittel aus sich und den Nachbarn links und oben. Unter der Waffe bleibt die Hälfte des Lichts. Der Würfel (`Legs15`) wirft keinen, die Alien-Beine (`Legs16`) ihren eigenen, größeren (`alien_shadow_*` in `adjust.ini`). Keiner bei einer Neigung der Kamera ab 62/256, keiner, wenn die Mitte des Robos nicht im Bild ist. Bei einem gebauten Robo wird er im zweiten Drittel des Leuchtens stärker.

Annahmen der Engine: Das Leuchten (`draw_glow`) bleibt ungefiltert, und die Mipmap-Stufe wird je Dreieck gewählt statt je Bildpunkt, damit beide Renderer dasselbe Bild zeigen. Die Tiefenprüfung bleibt beim Schatten der Alien-Beine an, das Original schaltet sie dort ab.

## Kämpfen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/combat.cpp`. Aus der Exe gelesen. Am Orakel nachgemessen sind nur die Raketen des Spielers (siehe „Raketen am Orakel“), der Rest nicht.

**Trefferpunkte.** `InitialEnergy` der Beine mal `initial_energy_base` (5), bei zwei Beinen 500. Zerstört ist ein Robo erst **unter** 0.

**Schaden.** `base_damage` (70) Prozent der Feuerkraft, gerundet, mindestens 1 (`0x43faf0`). Der Faktor 0,01 ist in der Exe eine 32-Bit-Zahl (`0xe4c0c0`), eine Hälfte liegt darum knapp darunter und wird abgerundet: aus 17,5 wird 17. Booster ändern das (Feuerkraft mal 1,3, Schild mal 0,7), die Alien-Verteidigung teilt durch 5.

**Sonderregeln der Beine beim Schaden** (ROB-5975, aus der Exe gelesen; umgesetzt in `World::hurt` und `World::soaks`). Am Orakel gemessen sind die beiden ersten Punkte (A1, Beintyp der eigenen Robos per `copy` umgebogen, `trace`): zwei fahrende Propeller-Robos (250 Punkte) verschwanden ohne einen Zwischenwert, die Alien-Robos (4995 Punkte) blieben mitten unter den Gegnern unversehrt.

- `Legs6` (Propeller, Typ `0xce`): ist der Robo unterwegs (`legs+0x6c >= 0` oder `legs+0x20 != 0`), wird die Feuerkraft in `0x43faf0` durch 1000000 ersetzt, noch vor Boostern und Alien-Verteidigung. Jeder Treffer zerstört ihn also. Im Stand gilt der normale Schaden.
- `Legs16` (Alien, Typ `0xd8`): `0x43faf0` und `0x43fe20` kehren sofort zurück, auch eine Mine schadet nicht.
- `0x43faf0` (Slot `0x1c`) nehmen Schüsse, Druckwellen, Würfe, Säure, Wasser, Öl und ein sich schließendes Tor (`0x4a96b1`, Schaden 10000), `0x43fe20` (Slot `0x20`) die Mine und die Atombombe (`0x49c86b`).
- Ein eingefrorener Robo (Zähler bei Robo+0x3a0 nicht 0) wird von jedem Treffer zerstört, in `0x43faf0` wie in `0x43fe20`, wie viel Energie er auch noch hat. Das ist nicht das Erscheinen eines neuen Robos. Einfrieren kann nur die Nitrogrenade.
- Propeller und Antigrav (`Legs14`) halten ihre Höhe selbst (`0x44daa0`, Höhen unter „Missionen 13 und 14“). Über Gruben bleiben sie über dem ebenen Boden, Säure und Wasser erreichen sie nicht.

| Waffe | Treffer | Reichweite | Nachladen | Geschoss |
|---|---|---|---|---|
| Chain Gun (0) | dreimal `fp:4`, also 8 | 1199 | 36 Takte | trifft sofort |
| Raketenwerfer (1) | zwei Raketen zu `fp:25`, je 17 | 1400 | 72 Takte | 70 je Takt, 70 links und rechts versetzt |
| Laser (8) | zwei Bolzen zu `fp:10`, je 7 | 2000 | 144 Takte | drei Schritte zu 40 je Takt, 200 voraus, 60 seitlich, nach 2 und 15 Takten |
| Zielsuchende Rakete (2) | eine Rakete zu `fp:60`, 42 | 2000 | 108 Takte | drei Schritte zu 10 je Takt, siehe unten |
| Pulsgeschütz (9) | ein Puls zu `fp:60`, 42 je Robo | 1600 | 96 Takte | 50 je Takt, durch Robos hindurch, siehe unten |
| Eraser (10) | drei Geschosse zu `fp:27` | 1399 | siehe unten | 30 je Schritt, Bogenflug, siehe „Alien-Boni, Eraser und Caterpillar“ |

Nachladen: `base_reload_time` (60) Prozent von `ReloadTime` mal 2.

**Raketen am Orakel** (ROB-5452, `scenarios/fight.txt` mit `trace`, 148 Raketen): Der Raketenwerfer (`Head_RocketLauncher`, `0x444ed0`) baut die Klasse mit der Tabelle `0x52f660`, ihr Konstruktor zeigt auf den Eintrag `guided_rocket`. Jede Rakete hat `fp` 25 und `hs` 70, fliegt 70 je Takt, ein Treffer nimmt 17 (zwei zugleich 34), zwischen zwei Salven liegen 72 Takte. Die „trailed rocket“ (`fp:60`, `hs:10`) gehört zum Kopf `Head_HeatGuided`. Die Raketen pendeln im Flug um ihre Bahn, siehe unten.

**Pendeln der Raketen** (ROB-5500, `0x47c930`, Vtable-Platz 13 der Klasse `0x52f660`). In den ersten 16 Takten ab Abschuss kommt zum Schritt von 70 ein seitlicher Versatz: `x -= sin(Kurs) * 40 * s * cos(Takt * 22,5°)`, `y += cos(Kurs) * 40 * s * sin(Takt * 22,5°)`. 40 ist `guided_rocket_amplitude`, `s` ist -1 bei der Rakete, die auf der Seite Kurs + 90° startet, und +1 bei der anderen. Danach fliegt sie gerade. Der Versatz ist nicht in beide Achsen gleich phasig, darum hängt die Bahn vom Kurs ab: bei Flug entlang y pendelt eine Rakete von 120 Einheiten auf der einen bis 80 auf der anderen Seite ihrer Startlinie, bei Flug entlang x nur nach einer Seite (bis 201). Der letzte Schritt über die Reichweite hinaus pendelt nicht. Am Orakel nachgemessen: 72 Raketen aus `scenarios/fight.txt` mit `trace`, Abweichung höchstens 0,004 Einheiten (Takte, die das Original in ein Bild rechnet, fehlen im Protokoll).

**Raketen mit Waffenbonus spalten sich** (ROB-6011, aus der Exe gelesen, am Orakel nachgemessen). `0x47c080` gibt jeder der beiden Raketen einen Zähler von 10 mit (`+0x84`), `0x47c930` zählt ihn nach jedem Schritt herunter, bei 0 ruft es `0x47cac4` auf. Dort entstehen zwei weitere Raketen am Ort der ersten, die selbst weiterfliegt. Gemessen mit `tools/oracle/scenarios/split.txt` (Flug entlang +y): nach dem 10. Takt stehen die beiden ersten 700 voraus und 36,955 außerhalb ihrer Startlinie, die vier neuen beginnen genau dort (Kurse 42 und 79 sowie 24 und 97 bei Kurs 64) und fliegen ab dem nächsten Takt 70 je Takt. Ihre Höhe bleibt die beim Spalten. Die Spaltung am Robo (unten) ist nur gelesen:

- Kurs: der der ersten Rakete plus bzw. minus `15 + (Zufall & 31)`, in 256steln einer Drehung. Der Zufall ist der der Spiellogik (`0x537a4c`), zwei Ziehungen je Spaltung.
- Ziel: 1000 voraus (`0xe51224`), mit dem Zuschlag von einem Zehntel also 1100 Reichweite. Liegt das Ziel links oder oberhalb der Karte, entfällt die Rakete, gezogen wird trotzdem.
- Sie pendeln nicht (Seite `+0x7c` ist 0) und machen beim Start keinen Ton (`0x47f7c0` spielt ihn nur bei Seite +1). Feuerkraft und Tempo sind die der ersten.
- Neue Objekte kommen an den Anfang der Liste (`0x419f50`), sie fliegen also erst ab dem nächsten Takt.
- Trifft eine Rakete vorher einen Robo, spaltet sie sich dort (`0x47bf50`). Trifft sie eine Basis, nicht. Endet ihre Reichweite genau mit dem 10. Schritt, spaltet sie sich noch.
- Mit `super_booster` ungleich 0 (`0xb9ab70`) erben die neuen den halben Zähler und spalten sich erneut. In der `adjust.ini` steht 0, die Engine baut das nicht nach.

**Treffer am pendelnden Ort (belegt, aus der Exe gelesen):** `Shot::tick` (`0x488e70`) ruft zuerst `0x47c930` auf und prüft danach Basen und Robos (Radius 150, `0x48a550`, Vergleich mit 22500) an genau diesem Ort.

**Sehen.** Alle 20 bis 39 Takte (Spielzufall) prüft jeder Kopf die Gegner in Reichweite. Die Sichtlinie läuft über Viertelzellen; sie bricht an Zellen, die belegt sind und auf denen kein Robo steht, die Zellen der beiden Enden zählen nicht.

**Zwei Sichtprüfungen** (aus der Exe, ROB-5504). Welche gilt, hängt am Ziel, nicht an der Waffe. Die Köpfe haben dafür je einen Vtable-Slot:

| Ziel | Slot | Prüfung | Aufrufer |
|---|---|---|---|
| Robo | `0x44` (`0x4448e0`), darin `0x3c` (`0x444800`) | `0x4188a0`: die ganze Linie | Liste der Gesehenen (`0x444ae0`), Schuss (`0x43b58f`) |
| Zelle, also Basis | `0x40` (`0x444870`) | `0x419350`: ohne die letzten `can_see_ground_skip` (8) Viertelzellen | Angriffsbefehl (`0x440368` in `0x440260`), Anlaufen (`0x43b0fe`) und Schuss (`0x43c08c`) im Takt des Robos |

- `0x419350` hat nur einen Aufrufer, `0x4448b2` in `0x444870`, und diesen Slot haben **alle** Köpfe. Die zielsuchende Rakete stellt `0x445370` davor: mit Weapon-Bonus sieht sie eine Basis immer, sonst gilt auch für sie die gerade Linie und nicht die Breitensuche.
- Der Eraser fragt bei Robos gar nicht nach der Sicht (Slot `0x44` ist `0x445d70`), der Minenleger auch nicht (Slot `0x3c` ist `0x4443d0`, immer wahr). Er vermint also Robos hinter Wänden.
- Neben den Basen der 16 Missionen von Red Star liegt nichts, was den Unterschied zeigt (Umkreis von 4 Zellen um jede stehende Basis durchgerechnet). Der Test `every_head_shoots_at_a_base_past_a_wall_beside_it` stellt deshalb selbst ein Hindernis hin.

**Zielen und Schießen.** Ohne Angriffsbefehl wird alle 30 Takte das nächste sichtbare Ziel gewählt. Der Kopf dreht sich mit seiner `TurnSpeed` (Vorgabe 10) und schießt, wenn er weniger als `targetting_tollerancy` (3) daneben zeigt, geladen ist und das Ziel in Reichweite sieht. 10 Takte nach dem Nachladen dreht er zurück.

**Geschosse.** Sie fliegen geradeaus, wohin der Kopf zeigt, bis 1,1 mal die Entfernung beim Abschuss. Sie treffen den nächsten Robo eines anderen Spielers in 150 Einheiten. Raketen pendeln dabei um diese Linie (siehe „Pendeln der Raketen“) und fliegen über Hindernisse, Laserbolzen bleiben ab 4 Takten Alter an ihnen hängen.

**Angriffsbefehl.** Der Robo merkt sich den Gegner. Ein Robo des Computers läuft zu ihm hin, ein eigener nur, solange er nicht auf ihn zielt. Ein Laufbefehl hebt den Angriff auf.

**Gegner in A1.** Alle 3 Takte: Sieht einer der Robos des Computers einen Gegner, bekommen alle ohne Befehl den Angriffsbefehl auf den nächsten davon.

**Robo Funds.** Die Kosten eines zerstörten Robos kommen zurück, wenn seine Seele die Basis erreicht (`soul_delay` 60 Takte, dann der Flug mit 60 je Takt). Das gilt für jeden Spieler, dessen Basis steht (`0x4400a4`, `0x4f4380`, Ankunft `0x4f4720`).

**Zielsuchende Rakete** (`Head_HeatGuided`, Schuss `0x4450f0`, Konstruktor `0x47c2e0` nach `0x47ce44`, Flug `0x47d540`; aus der Exe).

- Eine Rakete je Salve, 100 voraus und 40 rechts vom Kopf (`0xe4d260`, `0xe4d264`).
- Der Weg wird einmal beim Abschuss berechnet (`0x4dc100`, acht Nachbarn) und führt zur Zelle, auf der das Ziel dann steht. Nur was eine Zelle belegt, sperrt ihn; Robos nicht. Ohne Weg fällt kein Schuss.
- Je Takt drei Schritte, jeder dreht höchstens um `ts` (5 von 256). Eine Wegzelle gilt im Umkreis von 100 als erreicht; nach der letzten fliegt sie 15 Takte weiter (`trailed_rocket_final_timeout`).
- Nach den drei Schritten trifft sie den nächsten Robo in 150 Einheiten. Eine Basis trifft sie unterwegs mit vier Fünfteln (48; `0x41e230`, Faktor 0,8 bei `0xe51280`).
- Sehen (`0x445470` nach `0x419910`): keine Sichtlinie, sondern eine Breitensuche über freie Zellen, acht Nachbarn, bis `ShootRange / 200 - 2` Schritte, also 8. Sie schießt damit um Hindernisse. Das gilt nur für Robos, zu Basen siehe „Zwei Sichtprüfungen“.
- **Vermutet:** die Reichweite in Luftlinie und die Wahl des nächsten Ziels gelten wie bei den anderen Köpfen.

**Pulsgeschütz** (`Head_PulseGun`, Schuss `0x445f10` nach `0x492570`, Konstruktor `0x492804`, Tempo `0x48a260`; aus der Exe). Ein Puls aus der Mitte des Robos, praktisch ohne Reichweitenende (1e11, `0x492d30`). Er geht durch Robos hindurch und merkt sich den zuletzt getroffenen; an einer Basis und, ab 4 Takten Alter, an Hindernissen endet er. Booster und Waffen-Bonus ändern die Werte.

**Vereinfacht oder offen:** die anderen Waffen, die Drall-Bahn junger Raketen, Schaden an Basen, die Höhe (Geschosse über Gräben) und die zusätzliche Dicke von Hindernissen an ihren Ecken fehlen. Die Dauer des Seelenflugs ist aus dem Ablauf **abgeleitet**.

## Kämpfen im Bild (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `engine/game/effects.cpp`, das Bodenlicht in `preview.cpp`. Die Zahlen stammen aus `adjust.ini`.

**Roboter im Bodenlicht.** Schüsse, Scheinwerfer und Schalter addieren in dieselbe Karte (`0x4a4230`), und nur die Zeichenroutine der Roboter (`0x43cd85`) liest sie neben Boden und Flüssigkeiten: ein Roboter neben einem Schuss nimmt dessen Farbe an, Pfützen, Autos, Raketen und Trümmer nicht. Am Orakel an A1 gesehen: neben Laserbolzen (ohne Seitenlicht) wird der stehende Roboter blauer, im Mittel seiner Pixel um 6 bis 12 Stufen.

**Mündungsfeuer (aus der Exe).** 35 Takte lang (`shooting_frames_no`) in jedem zweiten Bild: zwei Mündungen, 103 voraus und je 112 zur Seite, 55 über dem Sitz der Waffe, je zwei gekreuzte Quadrate mit `effect/gunfire/crossf01`, bis 120 groß, am Anfang und Ende kleiner und blasser. Am getroffenen Robo ein Funke (`effect/spark`, 140 hoch).

**Rakete.** Netz `effect/rocket`, 70 dahinter ein Schein, eine Rauchspur (beides unten unter „Sprites“), Höhe siehe „Höhe der Geschosse“ (Schein und Blitz nimmt das Original aus den Werten `trailed_rocket_*`). Laserbolzen: ein geneigtes Quadrat von 100 (`txt/laser1`), in der Engine 37 über dem Sitz (im Original 37 über der Höhe des Geschosses, `laser_level`, siehe unten).

**Einschlag und Zerstörung.** Eine Rakete platzt, wo sie endet, als Feuerball (`effect/bigjebut`, 14 Bilder zu je 3 Takten). Auch Laserbolzen, Puls und Eraser-Geschoss platzen so auf jedem Robo, den sie treffen (`0x489fa0`: Schaden, dann `0x45fdac`, Explosion Typ 7, Größe 60): am Robo, bis 99 zur Seite, 70 über seinem Waffensitz (`robot+0x384`). Bolzen und Puls platzen ebenso am Hindernis (`0x48919e`, Methode `0x489f50`). Ohne diesen Feuerball sieht man die Laser des Rechners kaum (ROB-5581). Auch jeder Treffer auf einer Basis platzt, siehe „Hauptbasen“. Der verstärkte Laser schießt statt der Bolzen zwei stehende Strahlen, siehe „Dauerstrahl“.

**Höhe der Geschosse** (ROB-6215, aus der Exe, die Raketen am Orakel gemessen). `0x43f6f0` hält am Robo zwei Höhen: `+0x384` den Sitz der Waffe und `+0x388` die Spitze ihres Netzes. Geschosse starten von der Spitze, nicht vom Sitz: Lenkrakete `guided_rocket_level` 100 darunter (nahe am Sitz, gemessen 102 bis 108), zielsuchende `trailed_rocket_level` 60, Puls `pulsar_level` 30, Eraser `eraser_level` 45. Die zielsuchende Rakete geht dann um `trailed_vert_speed` 5 je Zug (3 Züge je Takt) auf die feste Höhe 60 und bleibt, sobald sie 10 davon entfernt ist (`trailed_vert_accuracy`, `0x47d540`, gemessen 65 bis 70). Gezeichnet wird das Netz 45 über dem Ort (am Orakel gemessen: die Ecken in `tris` über ihre Texturkoordinaten den Ecken von `rocket.msh` zugeordnet, aus zwei Blickrichtungen, 45,3 bei unter 0,1 px Abweichung; `0x47c6c0` und `0x47d2b0` übergeben 25 davon, die übrigen 20 sind nicht erklärt), Rauch und Band 50 darüber. Dabei gesehen: das Original lädt `rocket.msh` im Maßstab 1 und hält ihn mit `rocket.vue` still, die Engine zeichnet ihn kleiner (0,6) und drehend. Die Raketen des Alien-Kopfs stehen unter „Alien-Rakete“.

**Höhe der Feuerbälle** (ROB-6138 und ROB-6215, aus der Exe). `0x45fdac` addiert `bitmap_effect_level_adjust` (70 nach oben, Global `0xac67a8`), nicht `explosion_level`. Der Ball steht also 70 über der übergebenen Stelle:

| Anlass | Adresse | Ball |
|---|---|---|
| Ende der Reichweite, Hindernis | `0x489e00`, `0x489f50` | 70 über dem Geschoss |
| Treffer am Robo | `0x489fa0` | 70 über dem Waffensitz des Ziels |
| zielsuchende Rakete | `0x47d540` | 170 über dem Geschoss am Ende, am Robo fest auf 170 |
| Robo zerstört | `0x48c4e4` | 170 über den Füßen (`explosion_level` 100 dazu), zehnmal |
| Ruine einer Basis | `0x48c2c0` | 170 über dem Boden |
| Kraftfeld | `0x4a315c` | 70 bis 99 über dem Boden |
| Basis ohne Geschoss | `0x41e23c` | 70 über dem Boden |
| Atombombe | `0x49c3c0` | 170 über dem Waffensitz des Trägers, die verstärkten Bomben 170 über Höhe 0 |
| Eraser am Ziel | `0x489e00` | 70 über der Höhe des Ziels |
| vom Magnetkopf Geworfener | `0x497080` | 70 über dem Robo, ohne Streuung |
| Infector am Robo | `0x4a1780` | 135 minus Höhe der Kugel: die Höhe geht verkehrt herum weiter, der Ball steht tiefer, je höher die Kugel flog |
| Infector unter dem Boden oder am Kartenrand | `0x4a1780` | 70 über der Kugel |
| Robo in Säure oder zu tiefem Wasser | `0x439f80` | 70 über dem Grund unter ihm, jeden 14. Takt |

Am Orakel gemessen: Laserbolzen an der Wand (Geschoss 108,9 hoch, Feuerball 178,9, der Bolzen selbst wird 37 darüber gezeichnet), zerstörter Robo (180,0 bei Füßen auf 10), Infector (75 bis 121). **Vereinfacht:** die Engine kennt das Sinken der Bolzen zum Ziel nicht und rechnet für sie mit dem Waffensitz.

**Flugende der Infector-Kugel** (ROB-6277, aus `0x4a1194` und `0x4a1780`). Die Kugel hat keine Reichweite. Je Takt sinkt sie um 0,97 des Höhenunterschieds zum Ziel mal Tempo durch Abstand (Ziel ist der Robo, bei einer Zelle 50 über Höhe 0, `0x440260`). Sie fliegt darum am Ziel vorbei, bis sie unter den Boden kommt oder die Karte verlässt, platzt dort als Feuerball und trifft in diesem Takt noch. Bergauf steigt sie bis zum Kartenrand. Hindernisse halten sie nicht auf (`0x404f70` fragt nur nach dem Kartenrand).

**Schuss des Kopfs.** Jeder Schuss lässt die Animation des Kopfs einmal ablaufen, ein Bild je Takt (`0x444700` setzt den Zähler, `0x444440` zählt bis zur Bildzahl). `laser.msa` hat 16 gleiche Bilder, der Laserkopf rührt sich also nicht; Chain Gun, Rakete, Puls, Eraser und Heatguided bewegen sich. Der Buzzer hält im Original ein Bild, die Engine behandelt ihn wie die anderen.

**Ton (aus der Exe).** Die Köpfe spielen beim Schuss (`0x51b860`): Chain Gun `wa-chain`, Rakete `wa-rockt`, Heatguided `wa-heat`, Minenleger `wa-mine2`, Oiler `wa-oiler`, Magnet `magnetic`, Laser `wb-laser`, Puls `wb-pulse`, Eraser `wb-erasr`, Buzzer `buzzer`. Wie laut und von welcher Seite, steht unten im Abschnitt „Ton“. Aufrufstellen in der Reihenfolge der Liste: `0x444e85`, `0x47f84c`, `0x47d1ac`, `0x4474df`, `0x494182`, `0x4469db`, `0x491ed1`, `0x49304b`, `0x4a2e98`, `0x49ffb2`. Angehört ist es **nicht**, die Testläufe sind stumm.

Ein zerstörter Robo gibt 10 Feuerbälle (`explosion_no`) im Umkreis von 200, bis 30 Takte verzögert, und zerfällt in die Objekte der Netze seiner Beine und Waffe, die fliegen, fallen und liegen bleiben (48 Takte).

**Seele.** Eigene Robos: nach `soul_delay` (60 Takte) die beiden Netze grau und addiert, in 14 Takten auf das Fünffache, dann schrumpfend zur Basis. Bei der Ankunft kommen die Robo Funds zurück, nach derselben Zahl von Takten wie vorher als Rechnung.

**Licht auf den Boden (aus der Exe).** Nur Schüsse: jede Ecke des Bodens bekommt die Farbe mal (1 - Abstand / 640) dazu. Rakete des Werfers gelb, jede vierte rot, die zielsuchende blau (`guided_rocket_flash_color`), Laser blau (`laser_flash_color`). Die Flecken beider Raketen liegen 60 hinter ihnen (`*_flash_displacement`, `0x47c8c0`, `0x47d4c0`). Explosionen werfen kein Licht auf den Boden.

**Licht auf Robos.** Rakete (255, 180, 0), voll bis 100, null ab 1500. Die zielsuchende Rakete (60, 60, 255) aus `guided_rocket_light_color`, Reichweite 1500 (`guided_rocket_light_range` ist das Quadrat), voll bis 1125 (`0x47ce44`). Explosion weiß, ihr Umkreis schwillt in 32 Takten bis 1000 an und wieder ab. Gewichtet wird mit dem Winkel der Fläche zum Licht. Das Original sammelt je Robo in sechs Würfelseiten, die Engine rechnet je Dreieck: **angenähert**.

**Vergleich** (`scenarios/fight.txt`, Aufnahmen `f001` bis `f200`; gegen `fight-*` aus `tests/test_mission.cpp`): Der Kampf im Original läuft nicht Takt für Takt wie der in der Engine (Spielzufall, andere Aufstellung), verglichen ist darum nach Augenmaß und nicht Pixel für Pixel. Laserbolzen mit blauem Bodenlicht, gelbes Bodenlicht unter Raketen, die Größe der Feuerbälle und die Balken stimmen sichtbar überein. Beide Renderer liefern dieselben Bilder.

Unterschiede und Vermutetes:

**Sprites** (`0x460820`, Vtable `0x52f0b0`; aus der Exe und mit `tris` am Orakel gemessen, `scenarios/sprites.txt`, ROB-5532). Ein Sprite ist ein Quadrat vor der Kamera, das **nach jeder Seite Größe * 1000 / 640** Welteinheiten reicht (auf dem Bildschirm Größe * 1000 / Tiefe Pixel). Es wird immer verodert (Zeichenmodus `0x20100`): der Software-Renderer nimmt aus der Farbe nur das Alpha als Palettenstufe (`a>>5 | (a>>4 & 8)`), die Farbwerte sieht man nicht. Alle Zeichenaufrufe und ihr Gegenstück in der Engine:

| Sprite | Zeichnet | Größe | Bilder | in der Engine |
|---|---|---|---|---|
| Feuerball | `0x4620b4` | 60 | `bigjebut` | ja |
| Leuchten beim Weapon-Bonus | `0x43f594` | 160 ± 15 | `robot` | ja (ROB-5465) |
| Funke am getroffenen Robo | `0x43e7c0` | `spark_scale` 50 | `spark` | ja, vorher ein Drittel zu klein |
| Schein der Werfer-Rakete | `0x47c6c0` | `trailed_rocket_glow_size` 100 | zufällig `flara5a`, `flara3a`, `flara4a`, `blast1` | ja, vorher Halbseite 50 statt 156 |
| Schein der zielsuchenden Rakete | `0x47d2b0` | `guided_rocket_glow_size` 50 | zufällig `flara1a`, `flara2a`, `blast3`, `blast5`, `blast6` | ja, vorher 50 statt 78 |
| Schein des Eraser-Geschosses | `0x4a1f70` | `eraser_glow_size` 120, Alpha 128 | zufällig `flara6a`, `flara3a`, `flara4a` | ja, vorher gar nicht |
| Rauchspur der Werfer-Rakete | `0x48b690` | `fire_trail_size` 75, je Ort mal 0,75 | `smokea` | ja, vorher nach Augenmaß |
| Spur der Explosionsteile | `0x48bb90` (Teile von `0x48c4e4`, Zeichnen `0x48ca90`) | `fire_trail2_size` 50 | `smokea` | ja (ROB-6090), siehe „Spur der Explosionsteile“ |
| Funken am kranken Robo | `0x43e7c0` | `infected_size` 20 | `magnet`, alle 20 mit demselben Bild (Bildzähler) | ja, vorher `spark` mit zufälligem Bild (ROB-6090) |
| Minenanzeige am Robo | `0x439474` | `danger_glow_size` 40, `danger_indicator_scale` 18 | `glow`, `danger` | ja (ROB-6090), siehe „Minenanzeige“ |
| Schein des Infizierers | `0x4a14e0` | `infector_glow_size` 30 | `glow` | ja (ROB-6175, vorher `flara1a`) |
| Spur des Infizierers | `0x48bd20` | `fire_trail3_size` 30 | `smokea` | ja (ROB-6175), siehe Mission 15 |
| Schein der Rakete der Aliens | `0x47e100` | `alien_rocket_glow_size` 140 | `flara*` | ja (ROB-6300), siehe „Alien-Rakete“ |
| Rauch am Ende des Dauerstrahls (Laser mit Weapon-Bonus) | `0x490d80` | 25 × 50 (ein Rechteck, `Gfx` +4) | `smoke1` | ja (ROB-6175), siehe „Dauerstrahl“ |
| Vorschau | `0x455940` | 10 und 15 | `bigjebut` | nein, **nicht untersucht** |

Höhe der Scheine über dem Ort der Rakete: Werfer 65, zielsuchend 55. Der Schein des Erasers liegt 20 über seinem Geschoss, 25 voraus und 25 zur Seite.

**Minenanzeige** (`0x439474`, aufgerufen aus `0x43e7c0`, wenn `robot+0x4a4` über 0 ist; ROB-6090, am Orakel mit `tris` gemessen, `scenarios/markers.txt`). Zwei verodert gezeichnete Sprites am Ort des Robos, `danger_indicator_level` (-15, also 15 darüber) über der Oberkante, die das Original in `robot+0x388` hält (die Engine nimmt wie bei den Ringen Waffensitz plus Oberkante des Waffenmodells): `glow` mit Größe 40 und `danger` mit Größe 18 (Bild: Bildzähler halbiert). Beide pulsieren mit s = sin((Bildzähler & 31) * 8 / 256 Umläufe): Alpha des Zeichens `danger` = rund(170 + 80 s), Alpha des Leuchtens = `danger_glow_alpha` (128) * Alpha des Zeichens / 256. Am Orakel stimmen Größen (21,9 und 48,6 Bildpunkte bei Tiefe 1646) und beide Alphawerte (0x60 und 0x30 bei s = -0,925). **Nicht nachgebaut:** die Anzeige an einer verminten Basis.

**Spur der Explosionsteile** (`0x48c4e4` baut die Explosion eines zerstörten Robos, `0x48cbc0` Takt, `0x48ca90` Zeichnen, `0x48bb90` die Spur; ROB-6090, `scenarios/markers.txt`). Jedes achte Teil (Waffe zuerst, dann Beine; ein Teil ist ein Objekt des Modells) zieht eine Spur von `explosion_trail_len` (16) Orten wie die der Rakete (`0x48b910`: je Takt steigt jeder Ort um 0 bis 3), aber nur alle `robot_explosion_trail_update_every` (2) Takte ein neuer Ort, anfangs alle auf dem Ort des Teils. Gezeichnet werden die Orte 2 bis 15 (die zwei neuesten fehlen) als `smokea`, Größe `fire_trail2_size` 50 (Abnahme `fire_trail2_decay` 1,0), Bild = Nummer des Orts, verodert mit dem Alpha min(Helligkeit, `explosion_trail_intensity` 128) * 2. Die Helligkeit eines Teils ist ein Byte, das mit 255 beginnt und mit jedem Aufprall und, solange es liegt, mit jedem Takt halbiert wird; unter `alpha_threshold` (20) entfällt die Spur. Am Orakel: fünf Spuren zu je 14 Sprites auf einem Ort am Anfang, 56,7 Bildpunkte breit bei Tiefe 1762 (50 * 1000 / 1762), Alpha 0xff, später 0xfe, 0x7e, 0x3e (Helligkeit 255, 127, 63, 31). **Vereinfacht:** Tempo, Schwerkraft und Aufprall der Teile bleiben nach Augenmaß (siehe unten), die Ruhe zählt die Engine als Aufprall.

**Dauerstrahl** (Laser mit Weapon-Bonus; `0x4902d8` schießt, `0x4909a0` baut, `0x490c60` Takt, `0x490d80` zeichnet; ROB-6175, am Orakel mit `tris` und aus dem Speicher geprüft, `scenarios/beam.txt`). Zwei Strahlen je Schuss, 30 Takte lang (`long_laser_duration`), alle 10 Takte Schaden (`long_laser_hurt_every`).

- Anfang: 35 voraus (`long_laser_displacement`) und 68 je zur Seite (`_spread`), 75 (`_level`) **unter** der Oberkante des Kopfs (`robot+0x388`, die Exe zählt Höhen nach unten). Ende: der angezielte Punkt in der Höhe des Ziels, beim Bauen festgehalten. Die Engine nimmt den Waffensitz des angezielten Robos, ohne Robo (Basis) den des Schützen (**angenommen**).
- Der Strahl wächst je Takt um ein Fünftel (`long_laser_len_add` 0,2) vom Kopf zum Ziel. Steht er voll, läuft sein Ende je Bild auf einem Kreis mit Radius 15, eine Runde in 16 Bildern.
- Gezeichnet als ein Viereck zur Kamera, 50 breit, verodert mit `effect/laser`: die Textur läuft je Welteinheit um 0,001 und je Bild um 0,375 ihrer Länge (rückwärts, Anfang `frac(256 - (Bild & 31) * 0,375)`).
- **Rauch** am Ende, sobald der Strahl voll steht: `smoke1`, verodert, 50 nach jeder Seite wie ein Sprite (`0x460f70` nimmt von 25 und 50 das Größere), bei 99 % des Wegs zum Ziel und 170 darüber (`long_laser_target_level` -100 und 70). Bild: Bildzähler. Die Farbe ist grau mit `+0x48` (+10 je Takt bis 40), der Software-Renderer nimmt aber nur das Alpha 255: der Rauch steht voll da. Am Orakel Farbe `ff282828`, Kante 67 Bildpunkte bei Tiefe 1487.
- Blaues Licht auf Robos an beiden Enden, je Strahl ein Paar (`long_laser_light_color`, `_range` 2000000 als Quadrat, `_level` -100).
- **Nicht geprüft:** das Licht auf dem Boden. Die Engine leuchtet unter dem Ziel blau wie unter den Bolzen. Die Methode des Strahls dafür (`0x4911d0`) liest nach dem Lesen der Exe einen Zeiger als x-Ort, im Original leuchtet dort also **vermutlich** nichts.

**Rauchspur** (`0x48b5e0` Konstruktor, `0x48b910` Takt, `0x48b690` Zeichnen). Die Spur hält die letzten 8 Orte der Rakete (am Anfang achtmal den Startort). Jeder Ort steigt je Takt um einen eigenen Wert von 0 bis 3. Gezeichnet wird ab dem dritten Ort (die zwei neuesten fehlen), je Ort zwei Sprites: auf halbem Weg zum neueren Nachbarn und am Ort, Bild 2i und 2i + 1 modulo 4. Die Größe ist 75 * 0,75^i, also 42,2 bis 10,0; genau diese Werte stehen in den Dreiecken des Originals. Ist die Rakete fort, löst sich die Spur von ihr (`0x419f50`), nimmt je Takt den letzten Ort noch einmal auf und lässt einen Ort mehr weg, bis keiner bleibt (`0x48a920`). Die zielsuchende Rakete und der Eraser ziehen statt dessen ein Band.

**Band** (`0x48a950` Konstruktor, `0x48aa10` neuer Ort, `0x48b5a0` Takt ohne Rakete, `0x48aa80` Zeichnen; Textur `effect/bluetr`; aus der Exe und mit `tris` am Orakel verglichen, ROB-5612). Die zielsuchende Rakete (`0x47ce44`) hat 20 Orte, Breite 50, Verblassen 0,8.

- Je Takt ein Ort (`0x47d540`): `trailed_rocket_trail_delay` (60) hinter der Rakete, 50 über ihrem Ort und auf einem Kreis mit Radius 20, der in 16 Bildern herumläuft. Jeder zweite Ort kommt neu hinzu, die übrigen überschreiben den vordersten.
- Gezeichnet als Streifen quer zum Blick, jedes Stück mit der ganzen Textur. Am Ort k ist es 50 * 0,9^max(k, 1) breit und die Ecken haben Alpha 255 * 0,8^k.
- Ist die Rakete fort, wiederholt es den letzten Ort und lässt bei jedem zweiten Takt ein Stück mehr vom Kopf her weg.
- Der Software-Renderer verodert die Texel, grau beleuchtet nach dem Alpha (höchstens Stufe 14 von 15). Die blaue Farbe, die die Exe setzt (`0xff0000ff`), sieht man dort nicht: das Band ist weißlich. In Aufnahmen mit 3D-Beschleunigung ist es blau (**vermutet**: `rr_dx5`/`rr_glide` nehmen die Farbe). Die Engine folgt wie überall `rr_soft`.
- Die Engine interpoliert das Licht stufenlos statt in den 15 Stufen und ist bei einem quer liegenden Band 6 % schmaler (**angenähert**).

**Band und Geschoss des Erasers** (ROB-6095; aus der Exe und am Orakel gemessen, `scenarios/eraser.txt`: die Bandorte aus dem Speicher und die Dreiecke dazu liegen auf 0,3 Bildpunkte dort, wo `eraser_place` sie setzt).

- Jedes der drei Geschosse zieht dasselbe Band wie die Rakete, mit 15 Orten, Breite 25 und Verblassen 0,86 (`eraser_trail_*`). `Shot::tick` (`0x488e70`) nimmt nach **jedem Schritt** einen Ort auf (`0x4a2420`), also vier je Takt, bei nahem Ziel acht; beim Ankommen keinen mehr.
- Der Ort liegt 25 zur Seite (`eraser_trail_spread`), 10 hinter dem Geschoss (`_displacement`) und 10 darüber (`_level`). Am Anfang liegen alle 15 auf dem Geschoss selbst.
- Höhe: Start `eraser_level` 45 unter der Spitze der Waffe, gleichmäßig hinab auf den Boden am Ziel. Dazu ein halber Sinus: das mittlere Geschoss 100 nach oben (`eraser_vert_amplitude`), die äußeren 50 nach unten, unter 500 Entfernung beide halb.
- Am Kopf zeichnet `0x4a1f70` den Schein und das Modell `effect/kometa05` (Maßstab `eraser_load_scale` 0,12, verodert). Am Boden leuchtet `eraser_flash_color`, weiß (`0x4a2600`); das orange `eraser_light_color` liegt nur auf den Robos.
- Am Ziel platzt jedes Geschoss als Feuerball (`0x489e00`), bis 65 zur Seite (`rocket_explosion_displacement`).

**`draw_glow` mit beliebigen Dreiecken** (ROB-5532): Direct3D und Software-Renderer zeigen auch bei überlappenden Fächern dasselbe. Einzelne Pixel weichen ab, wenn eine affine Texturkoordinate genau auf der Kante eines Texels liegt; dasselbe Dreieck weicht dann auch mit `draw` ab (an zufälligen Fächern nachgestellt). Das deckt `renderer_slack` in den Tests ab, es sind also nicht nur Vierecke sicher.

Unterschiede und Vermutetes (weiter):

- Welches Bild ein Feuerball zeigt, zieht das Original aus dem Zufall; die Engine nimmt immer `bigjebut`.
- Tempo und Schwerkraft der fliegenden Teile sind nach Augenmaß gesetzt. Das Modell `effect/xplode` wird nicht gezeichnet.
- Das Original zieht Schein und Farbe des Bodenlichts einer Rakete aus dem Zufall, die Engine nimmt die laufende Nummer des Geschosses.
- Die Winkel des Mündungsfeuers wandern im Original in kleinen Schritten, in der Engine springen sie.
- Die Seele schwillt im Original zusätzlich seitlich (`soul_xamp`, `soul_yamp`).
- Die Geschosse haben keine Höhe über dem Gelände: sie fliegen in der Höhe des Robos, der sie abgefeuert hat.
- Es fehlen die Klänge der Einschläge; Explosionen zerstörter Robos sind stumm.

**Puls im Bild** (`0x4928a0`, Texturwerte `0x492d50`, Licht `0x492bf0`; aus der Exe). Eine flache Fläche mit `effect/pulsar`, 30 über dem Boden (`pulsar_level`), quer 150 zu jeder Seite (`pulsar_max_size` mal 100), längs 1,5 mal (100 + 40 · Sinus), der Winkel wächst je Bild um 16 von 256. Die Helligkeit läuft von 128 bis 255 (Bild mal 8). Auf den Boden wirft er gelbes Licht (`pulsar_flash_color`). Am Orakel gesehen (`scenarios/mission2.txt`, weitergeführt bis zum Kampf): ein schmaler gelber Ring mit heller Vorderkante. **Vermutet:** dass der Zähler der Schwingung der Bildzähler ist.

## Der Computergegner (aus `rr_soft.exe` GOG 1.08 gelesen, Teile am Orakel gesehen)

Umgesetzt in `engine/game/ai.cpp`, `world.cpp` und `combat.cpp` (ROB-5457, ROB-5458), nur für die Missionen 1 bis 3 der Red Star. Jede Mission hat eigenen Code: Aufbau über die Tabelle `0x52f4f0`, Takt über `0x52f420`.

**Takt** (`0x47baf0`): alle 3 Takte (`computer_ai_every`). Zuerst geht der Bauauftrag, den die Mission beim letzten Mal gewählt hat, in die Produktion (`0x4b1e90`), sobald das Geld reicht. Dann läuft der Code der Mission.

**Bauen des Rechners.** Geprüft werden nur Geld und Basis (`0x4b1d0c`), nicht die angebotenen Teile. Preis mit Booster (`0x4b1c64`): ohne nichts, Nummer 0 bis 5 kosten 50, Nummer 6 kostet 300, 7 und 8 kosten 150; die Engine rechnet dieselben (`World::cost`). Bauzeit wie beim Spieler, in den Missionen 10, 14 und 15 kürzer (`0x4b1d5c`, Abschnitt „Bauen“). `computer_prod_time` wird geladen und nie gelesen.

**Mission 2** (Aufbau `0x4f7030`: 1500 Robo Funds für den Spieler, 2300 für den Rechner; angeboten sind die Waffen 0, 1, 2 und die zwei Beine. Takt `0x4f62f0`):

| Lage | Bauauftrag |
|---|---|
| weniger als 2 Pulsgeschütz-Robos, gebaute und bestellte | Pulsgeschütz (9) auf Zweibein (8), ohne Booster |
| sonst | Laser (8) auf Jet Car (12) mit Speed-Booster (0) |

- **Wachen** (Pulsgeschütz): gehen auf eine der Zellen (21, 22) oder (22, 22) in der Mitte der Karte und bleiben dort stehen. Sobald sie eine davon betreten, endet ihr Weg (`0x47b8b0`, `0x4401d0`).
- **Sucher** (alle anderen): ziehen einen von acht Wegen über die Karte (`0x4f6524`, Spielzufall mal 8) und gehen danach auf die Basis des Spielers los.
- Steht die Basis des Spielers nicht mehr, greifen alle an, wen sie sehen.

Am Orakel gesehen: die beiden Wachen stehen nebeneinander in der Mitte, das Geld eines zerstörten Robos kommt ganz zurück (1150 auf 1500), der Bauschirm bietet die drei Waffen und nur das Zweibein an.

**Mission 3** (Aufbau `0x4f76d0`: 1600 Robo Funds für den Spieler, 3000 für den Rechner, neun Boni auf der Karte; Takt `0x4f70c0`). Steht die Basis des Spielers nicht mehr, greifen alle an, wen sie sehen. Solange sie steht:

| Lage | Bauauftrag |
|---|---|
| weniger als 4 Eraser-Robos, gebaute und bestellte (`0x4b2100`) | Eraser (10) auf Zweibein (8), ohne Booster |
| sonst | Waffe 8 oder 9 auf Zweibein (8), Booster -1 oder 0, beides gewürfelt |

- **Wachen** (Eraser): je einer auf den ersten freien der vier Posten mit Defense-Bonus, in dieser Reihenfolge: (7, 7), (17, 6), (20, 6), (7, 14). Dort nehmen sie den Bonus auf.
- **Angreifer** (alle anderen): warten, bis mehr als zwei fertig sind, dann gehen sie zusammen auf die Basis des Spielers los.
- Am Orakel gesehen (`scenarios/mission3.txt`, Zellen mit `peek` gelesen): nach rund 4000 Bildern liegt auf keinem der vier Posten mehr ein Bonus, die Wachen stehen dort mit Ringen.

**Nur eine Sorte Robos.** Der Bauschirm nimmt in Mission 3 keine Klicks auf Teile mehr an, sobald der erste Robo bestellt ist (Spielerseite, Missionsnummer 2, Merker `0xa7d9bc`; gesetzt beim Bestellen `0x419ffc`, gelöscht beim Laden). Eine eigene Siegregel hat die Mission nicht (`0x47b980`).

**Ende der Mission** (`0x479a20`, `0x47b980`): ein Spieler ist erst draußen, wenn er weder eine Basis noch einen lebenden Robo hat. Ist der Mensch draußen, ist die Mission verloren; sind alle anderen draußen, gewonnen. Mission 1 ist zusätzlich mit dem dritten verlorenen Robo verloren (`Spielwissen` bestätigt). Mission 4 entscheidet im Code ihres Computergegners (unten), die Sonderregeln der übrigen Missionen (`0x47b980`) sind **nicht gelesen**.

**Vereinfacht:** Der Speed-Booster wirkt (zwei Schritte je Takt, siehe „Laufen“; Jet Car geht damit 12 je Takt), wird wie im Original nicht gezeichnet. Ein Wachposten, auf dem ein Robo steht, wird nach dem nächsten Ziehen erneut angelaufen.

## Alien-Boni, Eraser und Caterpillar (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/world.cpp`, `combat.cpp`, `effects.cpp`, `mission.cpp` (ROB-5458, ROB-5505).

**Ablage.** Ein Bonus steht als Zahl in den Zellbits `0x380` (Zellen ab `0x89df8c`): Speed 1, Defense 2, Weapon 3, Intelligence 4. Mission 3 legt Defense auf (7, 7), (20, 6), (17, 6), (7, 14) und Weapon auf (35, 2), (33, 28), (27, 28), (33, 22), (27, 22).

**Aufnehmen** (`0x492160`, gerufen aus `0x439f80` bei `0x43a797`). Ein Robo nimmt den Bonus seiner Zelle und behält ihn; hat er Speed, Defense oder Weapon schon, bleibt der liegen. Intelligence nimmt er in jedem Takt wieder. Speed (`+0x488`), Defense (`+0x484`) und Weapon (`+0x48a`) verschwinden aus der Zelle, Intelligence (`+0x48b`) bleibt liegen. Die Zelle liest die Exe aus einem Unterobjekt des Robos (`[+0x20]+0x44/+0x46`); dass es seine Zelle ist, ist **vermutet**.

**Wirkung.**

| Bonus | Wirkung |
|---|---|
| Speed | die Bewegung läuft je Takt viermal (`0x439f80`) |
| Defense | Schaden durch Geschosse (`0x43faf0`) und Druckwellen (`0x43fe20`) geteilt durch 5, mindestens 1 |
| Weapon | Nachladen mit `BoosteredReloadTime` (Kopf `+0x88`); Raketen zielsuchend: ein Geschoss je sichtbarem Gegner, ohne Sichtlinie (`0x445270`); Laser: zwei Dauerstrahlen, alle 10 Takte Schaden an Basis und nächstem Robo in 150 (`0x4909a0`, `0x490c60`); Puls: ein Fächer aus 17 Pulsen von -40 bis +40 in 256teln (`0x492570`); Eraser darf stehende Robos angreifen (`0x445d70`) |
| Intelligence | keine; das Feld wird nirgends gelesen |

**Vermutet:** die Lebensdauer des Dauerstrahls ist `long_laser_duration` (30 Takte). Das Wiedererscheinen der Boni (`0x491f70`, `0x4920a0`) läuft nur bei gesetzter Booster-Einstellung `0x93e408`; in der Kampagne ist sie 0.

**Boni im Bild** (`0x471d60`). Speed: das Netz `effect/aliensp`, 1,2fach, dreht sich um 4 von 256 je Bild. Weapon: `effect/boost_4`, dreht sich um 1 je Bild. Defense: drei Quadrate mit `effect/shield` (`0x4395b0`), Halbseite 80 bis 120, sie schwingen zwischen Boden und 100 darüber, die Phase läuft um 2 je Bild, versetzt um 48. Intelligence: kein Bild.

**Boni am Robo** (`0x43e7c0`). Mit Defense schwingen dieselben drei Quadrate zwischen Boden und höchstem Punkt des Robos (`0x43f6a4`; den Punkt schreibt `0x433cd0` beim Zeichnen). Mit Weapon liegt ein pulsierendes Leuchten `effect/robot` über ihm (`0x43f594`): 70 über dem Robo, um 15 % zum Auge verschoben, Größe 160 ± 15, Periode 32 Bilder (`robot_glow_*` in `adjust.ini`). Ein Bild von `0x460820` reicht nach jeder Seite Größe * 1000 / 640, hier also 250. Am Orakel an Mission 7 nachgemessen (ROB-5465) und in A1 neben die Engine gelegt: gleiche Orte und gleicher Bildzähler, der Schein weicht daneben um wenige von 255 Stufen ab (`scenarios/bonus.txt`, ROB-5505).

Klänge und Meldungen beim Aufnehmen stehen unter den Statusmeldungen.

**Nachbilder** (`0x43e7c0`, Liste von 32 Ständen ab Robo+0x4b8, geschrieben in `0x439f80`). Ein Speed-Robo zeigt Beine und Kopf, wo er vor 3 und vor 5 Takten war (`robot_blur_len` 2, `robot_blur_delay` 2), mit dem Bild verodert, Alpha `robot_blur_alpha` 128 und dann halb, also Palettenstufe 12 und 2. Ein Stand, der in x, y und Höhe um höchstens 5 vom jetzigen abweicht, fehlt. Am Orakel im selben Moment eines Laufs deckungsgleich gesehen.

**Mündungsfeuer mit Weapon** (`0x43e7c0`). Zusätzlich zu den gekreuzten Quadraten steht an jeder Mündung das Netz `effect/chaingun.msh` (`chaingun_big_displacement` 97 voraus, `_width` 112 zur Seite, `_level` 30 über dem Sitz des Kopfs), gedreht wie der Kopf, Bild = Takte seit dem Schuss, verodert, Alpha 128 mit Anlauf und Auslauf über vier Takte.

**Eraser** (`Head10`: `ShootRange` 1399, `ReloadTime` 150, Munition `fp:27`; Schuss `0x4a2fa0`, Flug `0x4a21a0`).

- Ziel (`0x445b00`): nur Robos, die laufen oder direkt neben dem Schützen stehen (mit Weapon-Bonus jeder). Eine Sichtlinie zu Robos prüft er nicht (`0x445d70`), zu Basen dieselbe wie alle Köpfe (siehe „Zwei Sichtprüfungen“).
- Drei Geschosse, das mittlere gerade, die äußeren in einem Bogen: seitlich von 500 auf 10 abnehmend mal Sinus, unter 500 Entfernung halb so weit. Tempo `hs:30` aus `eraser` in `adjust.ini`, vier Schritte je Takt, also 120, unter 500 Entfernung acht halbe. `eraser_start_speed` (300) wird gleich nach dem Schuss damit überschrieben (`0x48a260`, ROB-6095).
- Treffer werden nur an den Schrittpunkten geprüft (nächster Robo in 150). Hat ein Geschoss die Entfernung beim Abschuss überschritten, platzt es dort ohne Prüfung.
- Die seitliche Auslenkung rechnet mit der Sinustabelle der Exe (256 Winkel, gerundet), die Höhe mit dem genauen Sinus.

**Caterpillar** (`Legs3` in `reflux.ini`): Tempo 3, Drehung 1, 190 Energie, 200 Metall, Wassertiefe 1, Laufmaske `0x1938001`. Laden und Animieren wie die anderen Beine.

**Ketten** (aus der Exe, ROB-5502). Die Materialien `ani_0` und `ani_1` von `robots/caterpil.txt` nennen Bildfolgen: `txt/cat/cat0`, `cat1` (Seite) und `cater0` bis `cater3` (Lauffläche). `0x407450` legt für jeden Materialnamen, der mit `ani` beginnt, eine Folge an (`0x4615a0`: lädt `<Name><n>.3df` oder `<Name><nn>.3df` für n bis 99). Ein Dreieck mit so einem Material zeigt das Bild `Zähler % Anzahl` (`Model::drawLit` `0x4224f0`). Den Zähler setzt `0x43cc10` je Robo: 0, und nur beim Caterpillar (Beinnummer `0xcb`), solange ein Zellschritt läuft, Bildzähler / 4 (`0x43cc7b`). Die `.ini` neben den Bildern nennt nur Ausschnitte (mit Zählfehler, `cat1`/`cat2` statt `cat0`/`cat1`), für Modelle wirkt sie nicht. Die Meshanimation selbst bleibt stehen (`ShopLoopBegin` = `ShopLoopEnd` = 0). Am Orakel bestätigt (`scenarios/caterpillar.txt`, Texturnummer je Dreieck mit `tris`): stehend Bild 0, laufend durch 2 bzw. 4 Bilder, eines je 4 Spielbilder, aufsteigend.

## Nitrogrenade (aus `rr_soft.exe` GOG 1.08 gelesen)

Kopf 12 (`Head_NitrogenGrenades`, Reichweite 800, Laden 900 Takte), eine Brainpower-Waffe: Red Star bietet sie nicht an, und kein Rechner dort baut sie. Umgesetzt in `engine/game/hazards.cpp`.

- **Schuss** (`0x446020`): zwei Rohre im Wechsel, Start 100 vor dem Robo und 80 zur Seite, Ziel 40 auf dieselbe Seite versetzt. Geräusch `nitrogen`.
- **Flug** (`0x493454`, `0x4936d0`): wie die Granate des Ölwerfers, Tempo und Steigen je Schuss um bis zu ein Zehntel gestreut. Ein fremder Robo im Umkreis 100 nimmt 50 Schaden. Trifft sie eine Basis (50 Schaden), ist sie ohne Wirkung weg. Am Boden springt sie (Tempo mal 0,25, Steigen mal 0,35, Geräusch `nitrob`) und zündet 16 Takte nach dem Liegenbleiben. In Wasser oder Säure zündet sie sofort und ohne Wolke.
- **Zündung**: jeder Robo eines anderen Spielers näher als 400 ist 600 Takte eingefroren (`freeze_timeout`, Geräusch `freeze`), außer mit Beinen, deren Vtable-Slot `0x80` 1 liefert: Propeller, Jet-Pack, Hovercraft, Antigrav, Würfel.
- **Wolke** (`0x4931e4`, `0x493280`, `0x4932d0`): `effect/cl.msh` mit `effect/ice.3df`, 20 Takte, wächst von 0,1 um 0,04 je Takt und verblasst, 20 über der Granate. Geräusch `nitrobum`.
- **Eis** (`0x493ed0`, `0x494ed4`, `0x495030`): liegt die Granate auf Wasser, gefriert es von dort aus, je Takt ein Ring von acht Nachbarn, auch über Säure. Jeder Robo auf einer erreichten Zelle ist 600 Takte eingefroren (`nitro_timeout`), auch ein eigener und einer in der Luft. Die Zelle verliert Wasser, Grube, belegt und fest (Maske `0x1a38001`), bekommt `0x80000` und ist begehbar. Belegt bleibt sie unter einem Robo und unter einem Hindernis, das mehr als 10 über das Eis ragt. Nach 600 Takten taut sie ringweise wieder auf.
- **Höhe**: auf Eis ist der Boden Ebene 0 (`0x4494f4`), die Fläche wird aber wie die des Wassers 60 darunter gezeichnet, ohne Wellen und grau. Die Robos stehen also über ihr, so wie im Original.
- **Eingefroren**: `Robot::tick` tut nichts außer herunterzählen (`0x439fc5`), auch Wasser, Säure und eine Mine warten. Jeder Treffer zerstört (`0x43faf0`, `0x43fe20`). Gezeichnet (`0x43cc10`) mit `effect/ice.3df` über dem ganzen Robo bei halber Helligkeit (`frozen_robot_intensity` 128).
- Die Materialien `ice_texture` in `effect/granat.txt` bindet das Original an `effect/ice.3df` (`0x407450`, `0x48f7ed`). Die Materialnamen in `effect/cl.msh` sind mit Nullbytes aufgefüllt.

Abweichungen: Trifft eine zweite Granate auf tauendes Eis, taut es in der Engine weiter; das Original legt dort eine kaputte zweite Fläche an. Die Übergangsstücke am Rand des Eises sind nicht nachgebaut. Am Orakel und an Videos ist nichts davon verglichen.

## Missionsende, Bericht und Spielstände (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gesehen)

Umgesetzt in `engine/game/game.cpp` (Ablauf und Türen), `report.cpp`, `save.cpp` und `menu.cpp`. Szenarien `end-won.txt` und `end-lost.txt`.

**Meldung (am Bild belegt).** „MISSION ERFÜLLT“ oder „MISSION FEHLGESCHLAGEN“ (`lang.ini` 501, 500) in `bigfont` mittig über der Ansicht, unten die Tip-Zeile „Mission beenden mit Enter“ (606). Sie bleibt, bis Enter kommt.

**Türen.** `effect/door.tga` in zwei Hälften, darauf „LEVEL n“ (505, Grundlinie 110, aus der Exe). Gemessen: sie schließen beschleunigt in 30 Bildern und öffnen in 15.

**Niederlage (am Bild belegt).** Nach Enter die Türen mit der Nummer derselben Mission, dahinter beginnt sie neu. Kein Bericht, kein Speichern, keine Frage.

**Sieg (am Bild belegt).** Türen mit der nächsten Nummer, dahinter der Raum: Zuom IV fragt, ob gespeichert werden soll. „Ja“ führt zur Liste der Plätze 1 bis 9 und zur Eingabe eines Namens, danach wie „Nein“ zum Bericht des Beraters, zu einer zufälligen Zahl (`advisor_funny_fact_1` bis `8`, `rand() % 8`) und zum Tip `A_<nächste Mission>`, dessen Blase sich selbst zum Ziel hat und damit schließt.

**Abrechnung (aus der Exe, `FUN_004d39a0`).** Die Rekorde stehen je Mission in `hiscores.dat` (Sekunden, Effizienz in Prozent, Stufe der Basis); das Original überschreibt sie nie. Je Wertung gibt es $3 000 000 für besser als der Rekord und $1 000 000 für gleich:

| Wertung | Wert |
|---|---|
| Zeit | Sekunden seit Beginn der Mission |
| Effizienz | (gebaute minus verlorene) mal 100 durch gebaute, 0 ohne Robos; die Startrobos zählen als gebaut |
| Basisenergie | Stufe 0 bis 3 der eigenen Basis |

Eine weitere Belohnung für die Mission gibt es nicht. Die Zahlen des Tages: Lebensdauer je Robo in Sekunden (Höchstwert als Minuten, Kleinstwert ohne 0 als Sekunden), meiste Abschüsse eines Robos, abgegebene Schüsse je Seite.

**Spielstände.** Das Original schreibt `save.<Platz>` verschlüsselt (32 KB, erstes Byte die Länge des Namens). Die Engine liest und schreibt diese Dateien **nicht**, sondern eigene `rr-save<Platz>.txt` neben dem Programm mit Seite, Kontostand und den Variablen der Gespräche.

Vermutet, angenähert oder offen:

- Die Engine misst die Zeit in Spielbildern (60 je Sekunde) bis zur Entscheidung, das Original mit der Uhr.
- Die Basis nimmt noch keinen Schaden, die Energie ist immer Stufe 3.
- Ein Schuss zählt je Auslösen der Waffe; wie das Original bei zwei Raketen zählt, ist **nicht geprüft**.
- Vor dem eingegebenen Namen zeigt das Original ein „-“, dessen Bedeutung unklar ist; die Engine zeigt keines.
- Der Ton der Türen (`wav/door.wav`) ist nach dem Namen gewählt.

## Tore und Bodenschalter (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/gates.cpp` (ROB-5459), das Leuchten dazu in `engine/game/effects.cpp` (ROB-5546).

- Die Schalter stehen in der `.trg` der Karte, jeder nennt die Zelle seines Hindernisses. Mehrere Schalter können dasselbe Tor öffnen (`0x4eacf0` verknüpft, `0x4ea9a0` drückt).
- Die Türzelle liegt je nach Drehung des Hindernisses zwei Zellen daneben: (2, 0), (0, 2), (-2, 0), (0, -2). Zu trägt sie die Zellbits `0x8800021` (`H` der Maske).
- Ein Tor ist offen, solange ein Robo auf einem seiner Schalter steht, und danach noch 100 Takte. Der Weg ist sofort frei oder zu, die Flügel laufen hinterher (`0x4a9550`, `0x4a9340`, Zustände zu, öffnet, offen, schließt; Endbilder `frame1`/`frame2` aus `obstcls.ini`).
- Ein zufallendes Tor zerquetscht den Robo in der Türzelle (10000 Schaden, zählt für niemanden).
- **Nicht nachgebaut:** Schalter vom Typ 1, die einrasten. Keine bisher gebaute Mission hat einen.

**Leuchten eines gedrückten Schalters** (`0x4ea9a0`, `0x4eb474`, Vtable `0x534c30`, am Orakel verglichen mit `scenarios/switch.txt`):

- Jede Schalterzelle ist eine eigene Gruppe (`0x4eacf0`). Jedes Betreten legt ein neues Leuchten an und setzt die Obergrenze aller Leuchten der Zelle auf `0x40`, jedes Verlassen auf `0x80`.
- Der Stand eines Leuchtens wächst je Takt um `switch_glow_update_speed` (4) bis zur Obergrenze, bei `0x80` verschwindet es (`0x4eb660`). Seine Helligkeit ist der Sinus davon (256 ist ein Kreis): gedrückt steht es nach 16 Takten auf dem Höchstwert, nach dem Verlassen ist es 16 Takte später weg.
- Licht: (144, 255, 144) mal Sinus als Bodenfleck (`0x4eb730`) und als Lampe über der Zellmitte, `-switch_glow_level` (30) hoch, Reichweite `switch_glow_range` (700), voll bis drei Viertel davon.
- Netz: `effect/sw-glow.msh` im Maßstab `switch_load_scale`, um `switch_dx`/`switch_dy` (103, -100) neben der Zellmitte, `switch_angle` (64) gedreht, 30 über dem Boden, mit dem Bild verodert (`0x4eb580`). Es steht **immer in voller Stärke** da, solange der Sinus nicht 0 ist: der Zeichenaufruf hat Alpha 255, die Farbe spielt beim Verodern keine Rolle (am Orakel mit gedeckelter Obergrenze gesehen).
- Der Ventilator-Schalter von Mission 5 hat dasselbe Netz und Licht (`0x4eb060`, Vtable `0x534c00`), sein Stand geht aber um `switch_glow_add_speed` (20) je Takt zwischen 0 und `0x40` (`0x4f90e0`).

## Mission 4: Konvoi und Mine Spreader (aus `rr_soft.exe` GOG 1.08 gelesen)

Tabellen je Mission: Aufbau `0x52f4f0` (Mission 4: `0x4f8630`, Geld 1600), Computergegner `0x52f420` (`0x4f7800`), Auslöser `0x52f590`. Level in `0xbccc24`, Ausgang in `0xb9a438` (1 gewonnen, 2 verloren).

**Konvoi** (`0x4f7800`, umgesetzt in `engine/game/ai.cpp`). Der Träger des Prototyps ist der Robo mit dem Magneton-Kopf (Beschreibung 105).

- Verloren, wenn der Träger zerstört ist oder die Zeile y = 1 erreicht (Tunnel). Gewonnen, wenn er als einziger des Konvois übrig ist.
- Sind höchstens zwei Pulse-Gun-Robos (Beschreibung 109) am Leben, gehört der Träger niemandem mehr (`+0x414` = 2) und bleibt stehen.
- Er ist von Anfang an passiv (`+0x480` = 1): die Zielwahl (`0x440660`, `0x440720`, `0x442350`) liefert dann nichts. Der Suchlauf `0x440b54` hält jeden anderen Spieler für einen Feind, die Eskorte kann also auf den herrenlosen Träger schießen.
- Der Konvoi fährt in Formation um den Träger von Wegpunkt zu Wegpunkt (Befehl `0x47b780`, Ankunft `0x47b8b0`), die Laser (Beschreibung 108) fahren voraus und legen sich auf die Lauer. Die Phasen stehen in `kStops` und `World::red_star_4`.

**Mine Spreader** (`Head3`, Vtable `0x52cc90`, umgesetzt in `engine/game/combat.cpp`).

- Ziel Robo (`0x447450`): er bekommt eine Zeitmine (`+0x4a4` = `mine_timeout`, 900 Takte). Zerstörte und schon verminte Robos sind kein Ziel (`0x447570`).
- Der Zähler läuft im Takt des Robos herunter (`0x439f80`), bei 0 folgt Schaden 10000000. Jeder andere Treffer zerstört einen verminten Robo sofort (`0x43faf0`).
- Ziel Boden (`0x4473e0`, `0x41e23c`): eine Basis in Reichweite bekommt eine Mine. Nach Ablauf (`0x41e140`) nimmt sie den Basisschaden von `mine_base_damage` (250); ein weiterer Treffer auf eine verminte Basis nimmt `base_damage` * 3 / 100.
- Nachladen: `BaseReloadTime` 60 * 1800 * 2 / 100 = 2160 Takte.
- Am verminten Robo steht die Restzeit in Sekunden (`0x43e7c0`).
- **Nicht nachgebaut:** die Anzeige an einer verminten Basis und die fliegende Mine mit Weapon-Bonus (`0x4f3a90`), weil keine Mission bisher beides hat. Die Anzeige am verminten Robo steht oben bei den Sprites (ROB-6090).

**Vergleich** (`scenarios/mission4.txt`, Testfall `mission_4_draws_its_gates`, 2026-12-20): am Start weichen 12,3 % der Bildpunkte ab (mit hellen Torrahmen 16,6 %), an der zweiten Kameraposition 10,2 %. Der sichtbare Rest liegt vor allem im Strudel der Basis, der in einer anderen Phase steht (**vermutet** als Hauptursache, nicht ausmaskiert gemessen), und in der Hinweiszeile. Die Renderer unterscheiden sich in 1 bis 3 Pixeln.

## Missionen 5 und 6: Gelände, Gebläse, Magneton und Buzzer (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/hazards.cpp`, `combat.cpp` und `ai.cpp`, geprüft in `tests/test_mission56.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Aufbau Mission 5** (`0x4f8910`): Geld 2400 gegen 3000, Rechnerbasis mit einer Stufe (`0xa7dddc` = 1), vier Gebläse (Modell `19ani` bei (5,29), (13,29), (22,27), (36,27)) und sechs Robos des Rechners (Buzzer auf Spider mit Reichweiten-Booster) bei (7,10), (13,11), (18,11), (25,11), (34,11), (42,11). Der Rechner (`0x4f8740`) gibt jedem einmal den Waffenbonus und befiehlt ihnen nichts.

**Schalter und Gebläse.** Betritt ein Robo die Zelle (22,33), ist das Ziel der Windstärke `blower_max_speed` (90), verlässt er sie, 0 (`0x4f86a0`, gerufen beim Zellwechsel `0x439eb4`). Je Takt (`0x4f90e0`) geht die Stärke einen Schritt aufs Ziel zu. Solange sie nicht 0 ist, läuft das Gebläse und schiebt jeden Robo, dessen Zelle in seinen beiden Spalten (x, x+1) liegt:

- in den Zeilen y-20 bis y-1 um bis zu `blower_y` (-40) je Takt nach Norden, dabei hält er an (**angenommen**: der Aufruf an den Beinen),
- in den Zeilen y+3 bis y+11 um bis zu `blower_y2` (15) nach Süden.

Geschoben wird nur auf eine freie Zelle ohne anderen Robo im Umkreis `robot_radius` (190). Der Schalter liegt selbst im Südwind des Gebläses bei (22,27). **Angenommen:** die Gebläse wehen vor den Robos eines Takts.

**Flüssigkeit** (`0x439f80`). Ein Robo liegt 10 über dem Boden unter ihm (`0x4498f0`, bilinear aus den Eckhöhen), im Wasser und in der Säure also tiefer.

- Säure: liegt er mehr als 5 unter dem ebenen Boden, nimmt er je Takt `acid_damage` (10) und tut sonst nichts.
- Wasser: ebenso, wenn die Zelle tiefer ist als `MaxWaterLevel` seiner Beine (`reflux.ini`: 2-Legs 1, 4-Legs 3, Amphibie 10).
- Flache Flüssigkeit ist nur Farbe: ohne Höhenstufe setzt das Original kein Säurebit (im laufenden Original gelesen, Mission A3, Zelle (11,9): Flags 0, die Nachbarn mit Stufe 1: `0x100000`). Die Engine hatte die Zellen gesperrt.

**Magneton** (`Head5`, Vtable `0x52cad0`). Auf eine Basis (`0x446980`): `magnetic_damage` (50). Auf einen Robo (`0x446a20`, `0x496e90`): sofort `magneton_damage` (120), dann fliegt er vom Schützen weg, je Takt `small_magnet_hspeed` (13), verlangsamt um `small_magnet_hdecel` (-0,1) (`0x497080`). Ist vor ihm eine besetzte Zelle (Punkt und `illegal_pos_radius` 90 in x und y) oder der Kartenrand (die erste Zeile und Spalte zählen als Wand), nimmt er `magneton_jebut_damage` (50), mit Waffenbonus beim Schützen 10000000, und bleibt liegen. Die Schlüssel `magnet_attract_range`, `magnet_attract_angle` und `magnetic_throw_range` werden geladen und nie gelesen.

**Flugbahn** (`0x497080`, Konstanten aus `0x497440`; am Orakel belegt, `scenarios/magneton.txt`):

- Jeder Takt des Robos setzt ihn zuerst auf seine Standhöhe (z = Boden - 10, `0x4498f0`, z zählt nach unten). Der Wurf addiert darauf seine Steiggeschwindigkeit: `small_magnet_vspeed` (-20), je Takt `small_magnet_vdecel` (1) mehr. Es summiert sich also nichts auf: er springt 20 hoch, sinkt gleichmäßig und unter den Stand bis auf den Boden.
- Trifft er den Boden unter der Nulllinie, liegt er auf dem Boden, die Geschwindigkeit kehrt sich um und wird mit `small_magnet_bounce` (0,7) kleiner. Ab `small_magnet_stop_level` (6) gilt er als gelandet. Auf ebenem Boden bleibt der Hüpfer über 6, er hüpft also bis zum Ende.
- Die Richtung dreht sich je Takt um `small_magnet_rot_speed` (30 von 256), der Wert wird danach mit `small_magnet_rot_decel` (250/256) kleiner: 30, 29, 28 bis 0.
- Der Flug endet, wenn das Tempo 0 ist (nach 130 Takten, 851,5 weit) und er gelandet ist oder fünfmal aufgesetzt hat, oder beim Aufprall (mit Explosion, `0x45fe30`).
- Sein Gehen bricht je Takt ab (`0x44fbb0`). Säure und Wasser rechnen mit der Standhöhe, wirken also auch während des Flugs.
- Beim Aufprall auf etwas auf der Karte klingt `colision` (Ton `0x68`, `0x497221`) am Ort des nächsten Schritts. **Angenommen:** der erste Schritt fällt in den Takt des Treffers (im Orakel einen Takt später).

**Buzzer** (`Head11`, Vtable `0x52cb40`, `0x49fca0`, `0x49fe70`). Nach `buzzer_const_frame` (7) Takten entlädt er sich `buzzer_shoot_timeout` + 1 (21) Takte lang und lädt erst danach wieder.

- Je Takt geht die Linie in Viertelzellen vom Schützen zum gezielten Punkt. Jeder Robo eines anderen Spielers darauf nimmt `buzzer_damage` (4).
- Steht er im Wasser, breitet sich die Entladung über alle zusammenhängenden Wasserzellen (acht Nachbarn) aus: jeder Robo darin, auch ein eigener, nimmt `buzzer_water_damage` (15) (`0x49f638`).
- Zuletzt trifft sie eine Basis am Ziel (`0x41e230`).
- Mit Waffenbonus reicht er `boostered_buzzer_range` (2000) weit, mit den Boostern 3 oder 8 noch 400 weiter (`0x446cc0`; 8 ist der Verteidigungs-Booster, vermutlich ein Fehler des Originals).
- Gezeichnet (`0x4a0250`, am Orakel belegt, `scenarios/buzzer.txt`) als Band aus fünf Stücken mit `effect/buzzer`, zur Kamera gedreht, von 60 über der Waffenhalterung des Schützen (`buzzer_level`) zu 60 über dem gezielten Punkt. Je Bild: das Ende wackelt um 30 (x mit Periode 16, y mit 64, Höhe mit 16 Bildern), die vier Zwischenpunkte weichen abwechselnd nach beiden Seiten um r * 0,00625 der Länge aus und alle um r * 5,625 in der Höhe (ein r von -8 bis 7 je Bild; `buzzer_amplitude`, `buzzer_level_amplitude`). Breite `buzzer_width` (100), in jedem zweiten Bild die Hälfte, die Textur alle zwei Bilder gespiegelt, je Stück Länge * 0,0016 Texturbreiten weiter.
- **Kein Bodenlicht:** `buzzer_light_*` werden geladen (`0x4a0c10`) und nirgends gelesen, die Licht-Methode des Buzzers ist der leere Standard (`0x41e090`). Auch im laufenden Original bleibt der Boden unter dem Band unverändert.

**Aufbau Mission 6** (`0x4f9d20`): Geld 550 gegen 3000, beide Basen mit einer Stufe, ein Verteidigungsbonus bei (9,3), ein Waffenbonus bei (42,30). Der Rechner hat eigenen Code, auch wenn es keine eigene Quelldatei gibt.

**Rechner Mission 6** (`0x4f97d0`, umgesetzt in `ai.cpp`). Die ersten 80 Denkschritte (240 Takte) tut er nichts (`0xd27b50`). Danach, je Denkschritt für einen Robo, den neuesten zuerst: alle gehen zur Basis des Menschen. Steht sie nicht mehr, beziehen die ersten fünf Posten bei (9,25), (17,13), (35,10), (32,14), (32,4), die übrigen greifen den ältesten Robo des Menschen an. Der erste Posten bleibt, die anderen vier jagen danach ebenfalls.

**Ringe des Strudels** (am Orakel gesehen): eine Basis hat so viele Ringe wie Stufen, der rote zuerst. In Mission 6 dreht über der eigenen Basis nur der rote. Die Zeichenschleife in der Exe wurde dafür nicht gelesen.

**Vergleich** (`scenarios/mission5.txt`, Testfall `missions_5_and_6_draw_their_views`, 2026-12-20): abweichende Bildpunkte (ein Kanal mehr als 24 auseinander) in Mission 5 am Start 11,8 % und am Gebläse 7,5 %, in Mission 6 am Start 14,9 % und bei den Gegnern 21,6 %; zum Maß: Mission 4 am Start 12,3 %. Sichtbar sind die Phase des Strudels, die Hinweiszeile und Wasser und Säure, die das Original verodert und die Engine addiert (unter „Flüssigkeiten“). Am Ende von Mission 6 ist der Kampf im Original ein anderer Zeitpunkt (**vermutet**: die Takte laufen nicht gleich). Die Renderer sind in allen vier Bildern gleich.

## Missionen 7 und 8: Vier Reifen, Ölwerfer, Tor, dritte Basis und Tunnel (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/hazards.cpp`, `combat.cpp`, `ai.cpp` und `effects.cpp`, geprüft in `tests/test_mission78.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Vier Reifen** (`Legs4`): `WalkSpeed` 5 wie zwei Beine, `Armor` 53, `MetalCost` 100 (`reflux.ini`). Die sechste Zahl in `a-07.ir` (7) ist der Angriffs-Booster.

**Ölwerfer** (`Head4`, Vtable `0x52c9f0`): `ShootRange` 799, `ReloadTime` 900, `MetalCost` 150.

- Er zielt nicht auf einen Gegner, der schon in fremdem Öl steht (`0x4467a0`).
- Die Granate (`0x4949d4`, Flug `0x494c30`): Flugzeit 0,05 je Einheit Weg, mindestens 15 Takte, Tempo 20, davon 0,8 am Boden entlang, Fall 3. Sie prallt mit einem Viertel ab, bleibt liegen und platzt nach `oil_grenade_timeout` (10) Takten. Wer an ihr vorbeikommt (100) und einem anderen Spieler gehört, nimmt 50, mit Waffenbonus 250. In Wasser, Säure und Gruben ist sie weg (**angenommen**, welche Zellflags das sind).
- Die Pfütze (`0x494114`): 3x3 Zellen (`oil_range` 1), `oil_timeout` 750 Takte.
- In fremdem Öl (`0x43f8d0`, eigenes Öl auf derselben Stelle hebt die Wirkung auf) schießt kein Kopf (`0x444690`), und die Beine laufen mit 0,01 des Tempos (`0x449820`).
- Das Öl des Waffenbonus hält ganz fest (`0x439f80`): der Kopf dreht sich, alle 32 Takte 5 Schaden.
- Gezeichnet (`0x4945c0`) als 16-Eck am Boden, Halbmesser min(Alter, 20, Rest) * 14 mit zitterndem Rand, deckend (Zeichenmodus 1) und grau beleuchtet: Bodenlicht je Ecke mal `oil_light_mult` (2).
- Nicht nachgebaut: das Feld `+150` der Pfütze (`0xba3ea4`, Bedeutung unbekannt). Die Granate ist ein flaches Bild statt des Netzes (`0x494b10`).

**Aufbau Mission 7** (`0x4fa790`): Geld 1600 gegen 2000, eine dritte Basis, Tempo-Boni bei (25,5), (24,9), (33,5), (32,9). Die Robos des Rechners vor dem Tor (x 30 bis 69, y 37 bis 80) haben Waffen- und Verteidigungsbonus.

- Die dritte Basis gehört keinem eigenen Gegner: was sie baut, gehört danach dem Rechner vor dem Tor (`0x47bdb0`, gerufen in `0x478720`).
- Seelen und Geld des Rechners gehen an die dritte Basis (`0x47bcf0`, `0x47bd20`).
- Einen Preis, den eine Seele zurückbringt, hat nur, was eine Basis gebaut hat (`0x4b1e90`): Robos der Missionsdatei bringen 0.

**Rechner Mission 7** (`0x4f9dc0`, Stationen in `World::red_star_7`). Er baut Laser mit Zwei Beinen und Tempo-Booster. Vier halten Posten an der dritten Basis, zwei holen dort die Boni, einer davon geht danach auf den Schalter (11,40), solange hält das Tor (28,40) offen. Die vor dem Tor ziehen hindurch und zur Basis des Menschen. Ist der Grund vor dem Tor (x 29 bis 42, y 38 bis 40) leer, greifen alle an.

**Aufbau Mission 8** (`0x4faa80`): acht Gruppen des Rechners rund um die Karte auf den freien Zellen ihrer Blöcke, abwechselnd Buzzer und Eraser, höchstens ein Puls-Kopf je Gruppe, Beine 8, 11 oder 12. Waffenboni bei (20,14) und (19,25). Das Original würfelt hier mit `rand` der C-Bibliothek, die Engine mit dem Zufall des Spiels, die Aufstellung der Teile ist also nicht dieselbe.

**Rechner Mission 8** (`0x4fa8a0`): nach 80 Denkschritten ziehen die Gruppen in gewürfelter Reihenfolge zur Basis des Menschen, je Denkschritt ein Robo. Die nächste folgt, wenn von der vorigen weniger als zwei leben. Ohne eigene Basis ist die Mission verloren.

**Tunnel** (`elements/tunel*.m`): `x` sperrt, `T` ist begehbar. Das Dach zählt nur für Beine, die springen, die bietet keine der beiden Missionen.

**Vergleich** (`scenarios/mission7.txt`, Testfall `missions_7_and_8_draw_their_views`, 2026-12-20): abweichende Bildpunkte in Mission 7 am Start 14,6 % und am Tor 13,6 %, in Mission 8 am Start 9,6 % und bei der Gruppe 12,7 %; zum Maß: Missionen 5 und 6 7,5 bis 21,6 %. Sichtbar sind die Phase des Strudels, die Hinweiszeile und Wasser und Säure. Die Ansicht mit einer Gruppe in Mission 8 ist nur nach Augenmaß verglichen (andere Würfel). Die Renderer sind in allen Bildern gleich. Das Licht der Scheinwerfer fehlte damals, es kam mit ROB-5531 dazu (unten, „Scheinwerfer“).

## Missionen 9 und 10: Kraftfeld, Amphibie, Hovercraft und der Rechner (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/hazards.cpp`, `ai.cpp`, `combat.cpp`, `mission.cpp` und `effects.cpp`, geprüft in `tests/test_mission910.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Kraftfeld** (`Head6`, `ReloadTime` 30, `MetalCost` 150). Der Kopf schießt nicht, er spannt Strahlen.

- Aufbau (`0x4455f0`): alle `forcefield_timeout` (15) Takte sucht ein Kopf die anderen Feldköpfe seines Spielers, die er sieht, und spannt einen Strahl zu jedem, dessen Abstand im Quadrat zwischen 0,8 und 1,01 mal dem des nächsten liegt (`force_field_tollerance1` und `2`) und der selbst noch keinen zu ihm hält. Beide Enden müssen stehen, mit Waffenbonus an einem Ende hält er auch im Gehen. In fremdem Öl baut der Kopf keinen auf.
- Schaden (`0x4a39a0`, `0x4a315c`): jeden Takt, `force_field_initial_power` (100) bis 400 Einheiten Länge, darüber 100 * 320 / Länge. Er trifft jeden fremden Robo, dessen Zelle auf der Linie liegt, einmal je Zelle.
- Basis: ein Strahl nimmt ihr `force_field_base_damage` (5). Gelesen, aber kaum erreichbar: die fünf Zellen unter der Basis sperren die Sicht, so dass kein Strahl nah genug an ihre Mitte kommt (alle Paare durchprobiert). Deshalb ohne Testfall.
- Bild (`0x48e4f0`): ein aufrechtes Viereck von 70 bis 150 über dem Waffenansatz (`robot+0x384`, `0x43f6f0`: Beine plus Drehpunkt; `force_field_down_level`, `_up_level`; `force_field_level` und `_displacement` stehen auf 0), Textur `effect/force`, verodert in voller Helligkeit (`force_field_alpha` wird geladen und nirgends gelesen). Das Bild läuft mit 0,03 je Takt (`force_field_speed`) und wiederholt sich alle 500 Einheiten (`force_field_map_scale`); dass v oben 0 ist, ist **angenommen**. In der Mitte des Strahls liegt ein blaues Bodenlicht; es reicht hier so weit wie das eines Schusses, nicht nach `force_field_light_range`.

**Amphibie** (`Legs5`, `WalkSpeed` 4,5, `Armor` 53, `MetalCost` 150, `MaxWaterLevel` 10): geht durch jedes Wasser. Wo es 90 oder tiefer ist, schwimmt sie und schaukelt zwischen 90 und 110 unter null (`0x44c400`).

**Hovercraft** (`Legs13`, `WalkSpeed` 6, `InitialEnergy` 130): schwebt 30 über dem Wasser und wird nie nass (`0x44dde0`). Die Engine hebt es sofort an, das Original um 5 je Takt.

**Aufbau Mission 9** (`0x4fbc20`): Köpfe 0 bis 5, Beine 0, 1 und 3, Geld 5000 gegen 1600. Waffenboni bei (37,31) und (21,1), Verteidigungsbonus (22,10), Tempobonus (6,23). Der Rechner wartet 80 Denkschritte.

**Rechner Mission 9** (`0x4fb550`, `World::red_star_9`). Er baut Laser, Puls, Eraser oder Buzzer auf Zwei Beinen, Spinne, Düsenwagen oder Hovercraft, gewürfelt. Gegen `0x4fb550`, `0x4fbc20`, `0x43faf0` und `0x4b1d5c` nachgesehen (2026-12-23): Boni, Schaden, Geld (5000 Mensch, 1600 Rechner) und Bauzeit stimmen; in diesen Punkten ist er nicht stärker als im Original (die Zielwahl `0x440660` und `0x442350` ist nicht verglichen). Jeder seiner Robos bekommt Tempo- und Verteidigungsbonus, nimmt also nur ein Fünftel des Schadens. Einer zusätzlich den Waffenbonus: er streift um die eigene Basis und geht auf alles, was er sieht. Die anderen ziehen zur Basis des Menschen, kämpfen gegen bis zu drei Gegner und fliehen vor mehr. Ohne Basis des Menschen jagen sie.

**Flucht** (Befehl 5, `0x43c4a4`): ein stehender Robo mit Gegnern näher als `min_escape_dist` (2000) geht auf die Zelle bis drei Schritte weit, deren Abstände im Quadrat zu diesen Gegnern die größte Summe haben. Zellen mit weniger als `available_penalty_threshold` (20) freien Nachbarn im Umkreis `check_penalty_radius` (2) zählen nur 0,3 davon. Ist keine besser als die eigene, geht er irgendwohin. Die Engine prüft das im Denkschritt, das Original jeden Takt.

**Aufbau Mission 10** (`0x4fc840`): Köpfe 0 bis 6, Beine 0, 1, 3, 4 und 5, Geld 2400, 5000, 1600 und 1600 für die vier Spieler. Waffenboni bei (2,12) und (36,37). Zwei Tore: Schalter (18,24) öffnet (17,22), Schalter (25,24) öffnet (26,22).

**Rechner Mission 10** (`0x4fbd00`, `World::red_star_10`). Er baut fünf Puls-Köpfe auf Spinnen, danach gewürfelte Köpfe auf Hovercraft, alle mit Angriffs-Booster. Die ersten besetzen feste Posten und Wege (Tabelle in `ai.cpp`), darunter die Schalter; den siebten Posten vergibt er nie. Die übrigen ziehen zur Basis des Menschen und schießen dort, je Denkschritt gehen zwei auf dessen Kraftfelder los. Hovercraft ohne Ende gibt es, solange seine Basis Geld hat.

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_twelfth_missions`, nur Maus und Tastatur, aus dem Spielstand nach Mission 8): vor Mission 7 kauft er beim Professor zwei Basisverbesserungen, vor Mission 9 vier weitere. In Mission 9 baut er zuerst einen Lenkraketenwerfer auf der Spinne mit dem Booster Feuerkraft, den er vorher beim Professor kauft. Der holt Verteidigungs-, Tempo- und Waffenbonus, belagert dann die Basis des Rechners und wartet schwer beschädigt nördlich der eigenen Basis, bis ihn die Welle einer eigenen Basisstufe heilt. Daheim halten höchstens zwölf Ölwerfer Posten um die Basis: Öl tötet nicht, mit mehr davon enden die Partien nicht. Alles Weitere sind Raketenwerfer, die zu dritt losziehen. Das gewinnt 49 von 64 Startzeitpunkten (0 bis 63 mal 7 Frames gewartet), vorher waren es 25 mit Neuladen nach jeder Niederlage; jetzt spielt der Test den Startzeitpunkt 0 ohne Neuladen. Gemessen dazu: der Rechner belagert die Basis des Menschen aus 8 bis 10 Zellen; die Welle einer Basisexplosion reicht rund 17 Zellen und trifft damit die eigene Heimwache, aber nicht die andere Basis (25 Zellen entfernt). Mission 10 gewinnen Raketenwerfer auf Amphibien, die geradeaus durchs tiefe Wasser gehen.

**Vergleich** (`scenarios/mission9.txt`, 2026-12-20, `m9-start`, `m9-computer`, `m10-start`, `m10-computer`, `m10-field` gegen die gleichnamigen Bilder aus `missions_9_and_10_draw_their_views` und `mission_10_draws_a_force_field_and_what_floats`): am Start weichen 8,4 und 8,9 % der Bildpunkte ab (Strudel in anderer Phase, Hinweiszeile), später 10,7 und 20,9 %, weil der Rechner würfelt und die Spieltakte beider Läufe nicht gleich laufen. Den Strahl zeigt das Original zwischen zwei gebauten Robos, die Engine in einer gestellten Aufstellung, verglichen nach Augenmaß: Farbe, Textur, Ansatz an den Köpfen passen. Beide Renderer liefern dieselben Bilder.

## Missionen 11 und 12: Würfelsturm und Jagd ohne Basen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/ai.cpp` und `mission.cpp`, geprüft in `tests/test_mission1112.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Aufbau Mission 11** (`0x4fd480`): Geld 2400 gegen dreimal 1600. Karte `a-11` mit vier Basen, ohne Startroboter, drei Tore mit fünf Schaltern: die Schalter (9,13) und (29,13) stehen in den Höfen der Rechner, (17,15), (20,15) und (23,5) draußen.

**Rechner Mission 11** (`0x4fc8d0`, `World::red_star_11`, drei Rechner). Jeder bestellt Würfel (`Legs15`) mit Reichweiten-Booster, der Kopf ist gewürfelt: `LogicRand & 1` wählt Buzzer oder Puls. Die nächste Bestellung folgt `a11_release_timeout` (90, geladen bei `0x4fd430`) Denkschritte, nachdem die letzte in der Fertigung ist. Ein Würfel geht zu seinem Schalter und wartet davor; je Rechner gehen ein erster und dann ein zweiter weiter, klappen nahe der Basis des Menschen auf und greifen sie an. Verloren ist die Mission mit der eigenen Basis. Das Geld der Rechner reicht für genau zwei Würfel je Seite.

**Aufbau Mission 12** (`0x4fd560`): Geld 5000 und dreimal 2000, keine Basis. Karte `a-12` mit zehn Startrobotern: der Spieler hat zwei Raketenwerfer auf Kängurus und zwei Kraftfeld-Köpfe auf Zwei Beinen, der Rechner sechs Düsenwagen mit Puls, Eraser und Buzzer. Außerdem liegt ein Waffenbonus auf (6, 29): die Funktion schreibt die Bonusbits der Zelle bei `0x8ac7ec` direkt (Zellen ab `0x89df8c`, 16 Byte je Zelle, 128 je Zeile).

**Rechner Mission 12** (`0x4fd500`, `World::red_star_12`): jeder Robo des Rechners bekommt den Tempobonus und den Fluchtbefehl (oben, „Flucht“). Die Mission endet, wenn eine Seite keinen Robo mehr hat.

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_twelfth_missions`): In Mission 11 stellen sich sechs MG neben die Stellen, an denen die Würfel stehen bleiben, so dass diese nicht aufklappen können (nur mit vier freien Nachbarzellen) und nicht schießen; Raketenwerfer nehmen die Basen, danach lässt er die Würfel einzeln aufklappen. In Mission 12 steht ein Düsenwagen still, solange kein Robo näher als `min_escape_dist` ist: die beiden Kraftfeld-Köpfe stellen sich weit außen so auf, dass ihr Strahl durch ihn läuft, und wo keine solche Linie frei ist, treibt ein Raketenwerfer ihn weiter. Beides gewinnt nicht jedes Mal, deshalb lädt er den Spielstand neu und beginnt etwas später, höchstens acht Mal.

## Missionen 13 und 14: Schienenwagen, Nuke, Disturber, Snail (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/taran.cpp`, `ai.cpp`, `combat.cpp`, `world.cpp`, `hazards.cpp`, `snow.cpp` und `mission.cpp`, geprüft in `tests/test_mission1314.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Aufbau Mission 13** (`0x4fef10`): Geld 3900 gegen 5000. Karte `a-13` mit zwei Basen, einer Gleisschleife um die Basis des Rechners (`tr_tor`, `tor2`, `tr_rite`), vier Kreisschaltern (26,14), (26,24), (21,19), (31,19), auf denen je ein Eraser-Robo des Rechners mit Reichweiten-Booster steht. Die Funktion setzt vier Schienenwagen auf die Stücke unter (17,19), (35,19), (26,10) und (26,28).

**Schienenwagen** (`0x4ecf10` bis `0x4ee934`, Bild `effect/taran`): ein gerades Stück ist vier Zellen lang, `tor2` eine Zelle und wird viermal so schnell durchfahren, eine Kurve ist ein Viertelkreis mit `taran_radius` (500). Stücke mit gemeinsamen Enden hängen zusammen, ohne Nachbarn kehrt der Wagen um. Er rückt je Takt um `Tempo` Stücklängen vor (`0x4ee0a0`). Solange die Basis des Menschen steht, ist das Tempo `a13_taran_min_speed + besetzte Schalter * (a13_taran_max_speed - min) * 0,2` (`0x4fd610`, `0x4fedd0`), wer auf dem Schalter steht ist gleich. Ein fahrender Wagen zerstört je Takt den nächsten Robo innerhalb von 150, egal wessen. Stehen alle Schalter leer, stehen die Wagen und tun nichts. Das Original nimmt auch Basen mit (100000 Schaden innerhalb 50), auf `a-13` kommt kein Wagen so nahe, deshalb fehlt das. Im Bild (`0x4ee2f0`) liegt der Wagen nicht auf seinem Punkt: der Lader gibt dem Modell einen Versatz von 300 (`0x4ecf10`, `+0x730`), der sich mitdreht. Am Bild des Originals bei bekannter Wagenposition gemessen (Zeiger ab `g_objects`, x bei `+0x18`): 300 zur Seite, 95 längs, 30 über dem Boden.

**Rechner Mission 13** (`0x4fd610`, `World::red_star_13`): hält vier Disturber auf Zwei Beinen auf je einer Rundstrecke um die Basis und vier Eraser auf Spinnen auf den Schaltern (höchstens eine Bestellung je 50 Denkschritte, mit Waffen- und Verteidigungsbonus). Stehen beide Vierergruppen, bestellt er Teleporter mit gewürfeltem Kopf, die sich in Vierergruppen an festen Punkten sammeln und dann angreifen. Ohne Basis des Menschen greifen alle an.

**Aufbau Mission 14** (`0x4ffef0`): Geld 3000 gegen 15000, keine Startroboter, vier Tempoboni auf (15,10), (34,10), (15,13), (34,13). Die Basis des Rechners erholt sich nach `recharger_timeout` wieder (`0x41e194` prüft die Missionsvariable auf 13, das ist Mission 14), und er baut mit 6/10 der Bauzeit. Die Funktion schaltet außerdem Schnee ein (`enable_snow`).

**Rechner Mission 14** (`0x4ff1c0`, `World::red_star_14`): vier Pulsgeschütze und zwei Eraser auf Zwei Beinen halten den unteren Rand, danach bis 14 Robos Spinnen mit Laser, Buzzer oder Disturber und gewürfeltem Booster. Die Wachen schießen auf den gemeinsamen Feind, sobald sie in Zeile 41 oder darunter stehen; die Spinnen sammeln sich links oder rechts und greifen zu viert an. Dass der Booster zwischen zwei Bestellungen stehen bleibt und vorher der Tempobooster ist, ist **angenommen**.

**Nuke** (`Head7`, `0x4467e0`, `0x446890`, `0x49c220`, `0x49c3c0`): schießt wie jeder Kopf ab Reichweite 400, dann läuft ein Zünder von 90 Takten, in denen der Robo nichts anderes tut. Die Explosion nimmt jeder fremden Basis innerhalb `nuke_range` (1000) `nuke_base_damage` (300, mit dem Basisschutz 210), zerstört jeden fremden Robo darin und den Träger selbst. Dabei bekommt niemand einen Abschuss, auch nicht der Träger: Slot `0x20` wird mit Angreifer 0 gerufen (`0x49c858`), für die Regenbomben ebenso, im Abschlussbericht zählen diese Robos also nicht. Ein Ring wächst je Takt um 3,3 bis 80, die Kamera wackelt. Ringsum gehen `num_nuke_bombs` (150) Feuerbälle hoch (`0x49c3c0` ruft dafür `0x45fda0` mit Art 7, dieselbe wie bei einem Treffer): Richtung und Abstand bis `nuke_range` gewürfelt, 100 höher, jeder nach bis zu `nuke_display_delay` (40) Takten. Die Bedeutung dieses Werts ist **angenommen**. Krater hinterlässt die Nuke keine.

**Regenbomben** (`0x49cd84`, `0x49ce90`): mit dem Waffenbonus wirft die Explosion vier Bomben, ein Viertel Umlauf auseinander, die erste Richtung gewürfelt. Jede wartet bis zu `nuke_rain_delay` (40) Takte, fliegt mit `nuke_rain_horizontal_speed` (15) nach außen und mit 40 nach oben, verliert je Takt 1 (`nuke_vertical_acceleration`) und geht auf der Höhe 0 wie die Nuke selbst hoch, ohne neue Bomben. Das sind rund 81 Takte Flug und 1215 Weite. Erreichbar ist das in Mission 15: sie bietet den Nuke-Kopf an und hat Waffenboni auf der Karte. Ball und Schweif sind Leuchtflecke der Engine in den Farben `nuke_rain_ball_color` und `nuke_rain_trail_color`, das Original zeichnet eigene (`0x49d0e0`, nicht nachgebaut).

**Disturber** (`Head13`, `0x446d10`, `0x446dd0`, `0x446e90`, `0x49dbf0`, `0x49e350`, `0x49f330`): ohne Waffenbonus Reichweite 600, nicht `ShootRange`. Ein Schuss schickt vier Ringe im Abstand von 10 Takten, jeder um `disturb_ring_scale` langsamer, die bis `disturber_end_scale` (40) wachsen. Am Ende nimmt ein Ring jeder fremden Basis innerhalb 600 fünf Energie. Liegt keine Basis darin, stehen die fremden Robos innerhalb 600 und zwei Zellen für 60 Takte (`initial_malfunction_timeout`): sie laufen und schießen nicht, der Kopf zeigt irgendwohin. Die Farbe ist gelb mit fremder Basis in Reichweite, sonst türkis. Nicht nachgebaut ist der Waffenbonus (Berserker für 3000 Takte statt Stillstand): den Disturber gibt es nur als Kopf des Rechners (Mission 13 und 14), und auf diesen Karten liegt kein Waffenbonus.

**Snail** (`Legs7`, `0x44c4a0`): kommt nur in den Bildern `snail_walk_start` (32) bis `snail_walk_end` (54) ihrer 87 Bilder voran.

**Propeller** (`Legs6`) und Antigrav (`Legs14`): fliegen über Wasser und Säure, der Rotor läuft mit dem Bildzähler. Im Stand (`0x44daa0`) halten sie `propeller_height` (50) über dem Höheren aus Boden und Höhenkarte. Mit jedem Schritt (`0x44d8b0`) machen sie sich 50 über `-propeller_fly_height` (300) auf, also auf 350 oder über ein noch höheres Hindernis, und kommen wie das Jetpack erst voran, wenn sie höchstens 5 davon entfernt sind (`0x44d9e0`). Sie steigen und sinken um 5 je Takt. Am Orakel gemessen (A1, `tools/oracle/scenarios/propeller.txt`): frisch gebaut 45, unterwegs 345, nach der Ankunft wieder unten.

**Schienenwagen, Licht** (`0x4ee2f0`): der Wagen nimmt das Bodenlicht `taran_light_radius` (100) vor, hinter, links und rechts von seinem Punkt mal `taran_static_light_mult` (0,4). Die Flächen nach unten bekommen den Mittelwert der vier, die nach oben nichts, dazu die Lichter der Schüsse; kein Kanal liegt unter `taran_ambient` (50). Gezeichnet wird er mit `0x425870`: jede Ecke nimmt je Achse das Licht der Seite, zu der ihre Normale zeigt, so weit sie es tut, in 16 Stufen. Von oben sieht man ihn deshalb fast nur im Mindestlicht. Welche der vier Proben zu welcher Seite gehört, ist **angenommen** (+x zu +x).

**Schienenwagen, Schatten** (`hide_taran` = 0). Beim Zurücksetzen der Strecke (`0x4ecf10`, `0x4ece70`) rechnet `0x416ca0` eine Textur von 32x32 aus dem Modell von oben (`taran_shadow_scale`, `_dx`, `_dy`): unter dem Modell halb dunkel, weich gezeichnet. `0x4eeb10` legt sie als Quadrat (`taran_shadow_size_x`, `_y`) um den Punkt des Wagens auf `taran_shadow_level`. Am Orakel dunkelt außerhalb des Wagenumrisses **kein Bildpunkt** ab (`tools/oracle/scenarios/cars.txt`, Bild mit Wagen gegen Bild ohne). Die Ecken gehen dabei durch die Matrix von Bild 0 mit der Verschiebung -408,8 (am Orakel ausgelesen); damit fällt das Modell bis auf zwei Spalten aus der Textur (**vermutet**, dass das der Grund ist). Die Engine zeichnet deshalb keinen Schatten.

**Schnee** (Mission 14, `enable_snow`). `rr_soft.exe` lädt die Werte und zeichnet nie eine Flocke: die Variablen werden nur vom Lader `0x4f2d70` gelesen, die Textur nirgends. Nur `rr_dx5.exe` und `rr_glide.exe` zeichnen Schnee, gelesen ist `rr_dx5.exe` von der CD (Takt `0x4f4920`, erste Flocken `0x4f6090`, Nachschub `0x4f5550`, Böen `0x4f5740`, Bild `0x4f4da0`, Lader `0x4f59d0`); umgesetzt in `engine/game/snow.cpp`.

- `num_snow_drops` (500) Flocken. Eine neue kommt rund um den Boden am oberen Bildrand herein, höchstens `snow_angle` seitlich der Richtung zur Kamera, `snow_z_min` bis `snow_z_min` + 32767 mal `snow_z_scale` weit, von `snow_z_start` (-1400) aus gemessen, in der Höhe `-snow_init_z` (1100) minus bis zu 511.
- Sie fällt mit `rand * snow_speed_difference` + `snow_speed` und treibt dabei (-0,3, -0,2) davon mit; je Takt kommt `snow_gravity` dazu. Unter Höhe 0 beginnt sie oben neu.
- Alle paar Takte (bis `snow_change_timeout`) wechselt sie zu einer von fünf Richtungen und vier Steigungen (`snow_dist` je Takt) und kreist dabei mit einem von neun Radien.
- Alle paar Sekunden weht eine Bö (`wind_speed`, `wind_recharge`, `wind_update_speed`), die erste nach 1500 Takten.
- **Geräusch:** mit jedem Bö-Beginn spielt `0x4f56d0` `wind.wav` (Ton `0x70`, 5,1 s) einmal. Er läuft aus, das Ende der Bö stoppt ihn nicht. `wind_volume` ist 0, also voll.
- Was mehr als `snow_remove_dist` aus dem Bild ist, kommt oben wieder herein.
- Gezeichnet als Quadrat mit halber Seite `snow_scale` / Tiefe Bildpunkte, gedreht, eines der vier Bilder von `effect/snow`, Farbe `snow_color`, gemischt als Quelle + Ziel * (1 - Quelle). Die Engine addiert stattdessen (**Abweichung**, über hellem Boden etwas heller).
- Nicht nachgebaut ist der Zug der Ventilatoren auf Flocken unter `snow_env_min_z`. Welche der beiden Laufzeittabellen Sinus und welche Kosinus ist, ist **angenommen**.
- Verglichen ist das mit Videoaufnahmen der DirectX-Fassung, nicht Bildpunkt für Bildpunkt: das Orakel läuft mit `rr_soft.exe`.

**Regen und Gewitter** (Mission 5, `enable_rain`). Wie beim Schnee zeichnet nur `rr_dx5.exe` (und `rr_glide.exe`). `enable_rain` (`0xcf5ae4`) setzen genau zwei Aufbauten: Red Star 5 (`0x4fc3b0`, in `rr_soft.exe` `0x4f8910`) und Mission 8 der zweiten Kampagne (`0x50c760`, `rr_soft.exe` `0x508cc0`), die die Engine nicht baut. Gelesen sind Takt `0x4f2b10`, erste Tropfen `0x4f46c0`, Nachschub `0x4f5550`, Bild `0x4f2fe0` und `0x4f38a0`, Lader `0x4f4000`, Gewitter `0x4f90b4` und `0x4f91c0`; umgesetzt in `engine/game/rain.cpp`, geprüft in `tests/test_rain.cpp`.

- `num_drops` (500) Tropfen. Ein neuer kommt wie eine Schneeflocke herein (`rain_z_min`, `rain_z_scale`, `rain_z_start`, `rain_angle`), in der Höhe `-rain_init_z` (1000) minus bis zu 511. Er fällt mit `rain_speed` (20) + `rand * rain_speed_difference` und treibt dabei (-0,3, -0,2) davon mit, je Takt kommt `rain_gravity` (2) dazu.
- Was aus dem Bild ist, kommt mit den Werten des Schnees wieder herein (`0x4f5550` kennt nur diese).
- Kein Böenwind: eine Bö startet nur der Schneetakt (`0x4f56d0`, `enable_snow`).
- **Ventilatoren.** Die Standbilder `19still` schreiben beim Laden der Karte eine Windkarte (`0x45e2e0`, `0xcf1ae0`), ob sie laufen oder nicht: je nach Drehung die zwei Reihen davor und dahinter. In Mission 5 (alle vier um eine Vierteldrehung) sind das in den Spalten x und x+1 die Reihen y-2, y-1 (nach Norden) und y+3, y+4 (nach Süden). Ein Tropfen über so einer Zelle bekommt je Takt `rain_env_infl` (2) mal (0, ∓1, 0,4 aufwärts) dazu. `18still` würde nach oben blasen, Mission 5 hat keins.
- Unter Höhe 0 schlägt er auf: innerhalb der Karte entsteht ein Ring auf der Höhe `-rain_splash_level` (15), auf Wasser 60 tiefer, und der Tropfen beginnt oben neu.
- Ein Tropfen ist ein Keil vom Ort vor einem Takt (schwarz) zu zwei Ecken am heutigen (`rain_color`), dort `rain_scale` Bildpunkte zu jeder Seite; Textur `effect/ice.3df`. Ein Aufschlag ist ein Trapez mit halber Seite `rain_splash_scale` (auf Wasser `rain_water_splash_scale`) / Tiefe, die hintere Kante um `rain_splash_perspective` mal Neigung kürzer, Farbe `rain_drop_color`, die vier Bilder von `effect/rain.3df` je zwei Takte. Gemischt wird wie beim Schnee, die Engine addiert.
- **Geräusch:** `rain1.wav` (Ton `0x6a`) läuft in Schleife. `rain_volume` ist -300, also 3 dB leiser.
- **Gewitter** (`disable_storm` = 0): das erste nach 500 Takten, dann alle `storm_recharge` (800) mal 0,5 bis 1. Zum Beginn `thunder1.wav` oder `thunder2.wav`; `storm_timeout` (8) Takte lang blitzt es je Takt mit 1 zu `storm_freq` (2). Ein Blitz hat eine Helligkeit k von 0 bis 29: die Lichtkarte des Bodens bekommt (k/2, k/2, 128) dazu (`0x4ab660`, Blau aus `storm_flash_color`), und eine Lampe bei `storm_light_x/y/z` mit Reichweite `storm_light_range` (quadriert) leuchtet (k, k, 255). Dass der Puffer von `0x4ab660` die Lichtkarte des Bodens ist, ist **angenommen**; das Video zeigt das blaue Flackern auf Boden und Wasser.
- Verglichen mit einer Videoaufnahme von Mission 5 in der DirectX-Fassung: Länge und Richtung der Striche und das Blitzen passen, die schwachen Ringe gehen in der Kompression unter.

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_sixteenth_missions_and_ends_the_campaign`): Geld gibt es in beiden Missionen nur als Rückerstattung für verlorene Robos. In Mission 13 warten Raketenwerfer auf Kängurus südlich der Gleise und gehen zu sechst hinüber, kurz nachdem ein Wagen vorbei ist; wer noch wartet, schießt auf Angreifer nahe der eigenen Basis. In Mission 14 laufen Nukes auf Kängurus einzeln zur Basis des Rechners, zwei Kraftfelder bleiben zu Hause.

## Mission 15: Wirbelsturm, Infector, Alien-Waffen (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/combat.cpp`, `ai.cpp`, `hazards.cpp`, `world.cpp`, `effects.cpp` und `mission.cpp`, geprüft in `tests/test_mission15.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Aufbau** (`0x5013a0`): Geld 3500 gegen 15000, keine Startroboter, alle Köpfe und Beine im Angebot, sieben Waffenboni auf (10,37), (46,6), (47,6), (46,7), (47,7), (46,8), (47,8). Karte `a-15` mit den Basen auf (44,28) und (4,4) und zwei Toren: der Schalter (28,34) öffnet die Tür (42,18), der Schalter (43,36) die Tür (26,41). Der Rechner baut mit 6/10 der Bauzeit, und die Wellen einer platzenden Basisstufe gehören niemandem (`0x47bd20`).

**Keine Schalterregel.** Handbuchseiten und Walkthroughs nennen einen Schalter, der besetzt bleiben muss. In der Exe gibt es dafür nichts: Sonderregeln (`0x47b980`) haben nur Mission 1 und die Brainpower-Missionen, das Missionsende (`0x479a20`) prüft Basis und Robos, und der Eintrag der Mission 15 in der Schaltertabelle (`0x52f590`) ist leer. Die Mission läuft auch ohne jemanden auf einem Schalter weiter. Die Engine hat deshalb keine solche Regel.

**Rechner** (`0x500010`, `ai_a15.cpp`, `World::red_star_15`): bestellt ein Pulsgeschütz, einen Eraser, einen Infector (Reichweiten-Booster) und zwei Wirbelsturm-Werfer (Tempo-Booster) auf Zwei Beinen, danach bis 16 Robos mit gewürfeltem Kopf aus Laser, Puls, Eraser, Buzzer und Infector auf Zwei Beinen, Spinne, Jet Car oder Hovercraft. Neue Robos bekommen reihum eine Aufgabe: Wege zu festen Punkten mit Halt, Kampf unterwegs, Warten auf die offene Tür (42,18), Angriff auf die Basis, zwei bewachen den Schalter (28,34). Infector-Träger und drei weitere Trupps bekommen den Waffenbonus. Ohne Basis des Menschen greifen alle an.

**Wirbelsturm** (`Head14`, `0x447610`, `0x447720`, `0x4a4820`, `0x4a4d00`, `0x4a5080`, `0x4a5214`): startet 100 voraus und 10 zur Seite, fliegt die dreifache Entfernung mit `hs` 26 aus `tornado_params` in einem Bogen (Radius 30, 15 je Takt). Er packt den ersten fremden Robo, den er trifft (Schaden 24), trägt ihn und lässt ihn mit 50 Schaden fallen, an einer Wand, am Ende des Wegs oder wo die Beine nicht stehen könnten. Ein getragener Robo tut nichts. Eine Basis oder der Kartenrand beenden ihn ohne Schaden. Bild: Netz `effect/tornado` (`0x4a4a90`), wächst von 0,1 um 0,03 je Takt, dreht 20 je Takt, violettes Licht (`0x4a4c10`). Das Netz wird verodert gezeichnet (Modus `0x20100`) und steht damit in voller Stärke da: der Grauwert `tornado_intensity` 128 dunkelt nichts ab (mit dem Orakel verglichen, Kopf in A1 per `copy` getauscht). **Angenommen**: der Waffenbonus ändert beim Wirbelsturm nichts.

**Infector** (`Head15`, `0x446ec0`, `0x447290`, `0x4a1194`, `0x4a1780`, `0x4a14e0`): zwei Geschosse, 100 voraus und 80 zur Seite, die von der Höhe der Waffe auf die des Ziels sinken (um 97 % des Unterschieds); mit Waffenbonus abwechselnd eines. Eine fremde Basis in Reichweite verliert **in jedem Takt** 50 (mit dem Basisschutz 35), die Kugel fliegt weiter; Wände halten sie nicht auf. Ein Robo innerhalb 100 wird krank und die Kugel ist verbraucht. Ein kranker Robo verliert jeden zweiten Takt 2 Energie, ohne Ende (`infector_timeout` wird geladen und nie gelesen), mit Waffenbonus des Schützen steckt er außerdem eigene Robos innerhalb zwei Zellen an (`0x43a14f`). Am Kranken 20 weiße Sprites (`0x43e7c0`).

**Bild des Infectors** (ROB-6175; aus der Exe und am Orakel gemessen, `scenarios/infector.txt`). Jedes Geschoss sind drei Kugeln (eine mit Waffenbonus) auf einem Kreis mit Radius 30 quer zum Weg, 25 über seinem Ort, je 85 (von 256) auseinander; sie drehen sich um 14 je Takt, die beiden Geschosse eines Schusses gegenläufig. Jede Kugel ist das Netz `effect/bullet` (Licht `infector_color` 128), davor 10 voraus (`infector_glow_displacement`) der Schein `glow` (Größe 30, Alpha 128) und dahinter eine Spur von 8 Orten wie die der Raketen: `smokea`, Größe 30 (`fire_trail3_size`), Alpha 128, je Takt steigt jeder Ort um 0 bis 3, der neueste fehlt, das Bild am Ort i ist 1 + 2i. Das Geschoss leuchtet orange (255, 180, 0; Reichweite 1200, voll bis 100) auf Robos. Am Orakel: je zwei Geschosse sechs Scheine (Farbe `80ffc896`) und 42 Spur-Sprites (Farbe `80808080`), Kante 41 Bildpunkte bei Tiefe 1469.

**Ton:** `wav/whirlsta` beim Start, `wav/whirlwin` als Schleife am Wirbel, solange er fliegt, `wav/infector` beim Schuss, `wav/infect1` beim Treffer, `wav/infect2` als Schleife am Kranken.

**Tarnung** verkauft der Professor ab dieser Mission, wenn genau ein Maximum-Booster vorhanden ist. Ein getarnter Robo wird weder gesehen noch beschossen, bis er selbst schießt (`0x4453f0`, `0x4448e0`). Ein eigenes Bild dafür hat das Original nach bisherigem Lesen nicht.

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_sixteenth_missions_and_ends_the_campaign`): vorher beim Professor die drei Erfindungen (zusammen 22 Millionen), die dritte ist die Selbstreparatur. Dann entstehen nacheinander Schnecken mit wärmegelenkten Raketen, die über die Zelle (18,5) zur Basis des Rechners kriechen und unterwegs Infector-Träger zuerst nehmen. Die jüngste bleibt zurück. Wer die Basis abschießt, steht in ihren Wellen (bis 3430 weit) und stirbt angeschlagen daran; die zurückgebliebene repariert sich und bringt die Mission zu Ende. Gemessen vom selben Stand nach Mission 14: 13 bis 15 von 28 Startzeiten gewinnen (vorher 1 von 28). Ein verlorener Versuch wird neu geladen.

## Mission 16: die Alien-Mission (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/ai.cpp`, `gates.cpp`, `combat.cpp`, `world.cpp`, `effects.cpp` und `mission.cpp`, geprüft in `tests/test_mission16.cpp`. Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

**Aufbau** (`0x5166b0`): Geld 5000, keine Startroboter, die Basis des Rechners ist aus. Drei Alien-Robos (Kopf 16 auf Alien-Beinen, Tempobooster) starten auf (66,3), (68,12) und (76,12). Der Oststreifen der Karte (Spalte 78) ist gesperrt, das Feld vor der Superwaffe (x 39 bis 41, y 85 bis 88) frei.

**Aliens** (`0x513ee0`, `ai_alien.cpp` nach dem Namen **angenommen**, `World::red_star_16`): nichts zerstört sie. Sie gehen feste Wege: das erste stört erst die Basis des Menschen (mit einem Wurf zwischen zwei Stellen) und schließt sich dann dem Weg der anderen an, das zweite schaltet den Schild ab und geht zu den ersten Schaltern, die übrigen zu den zweiten. Wer als erster auf x 39 bis 41, y 87 bis 88 steht, gewinnt, sobald das letzte Tor offen ist.

**Schalter und Tore** (`0x513ce0`, `0x515ec0`, `0x513c50`, `0x5176f0`): zwei Gruppen aus je fünf Schaltern im Kreuz, um (49,56) und (40,74). Das Leuchten einer Zelle steigt, solange ein Robo darauf steht, und fällt danach. Leuchten alle fünf zugleich, öffnet die Gruppe ihre Tore für immer: die erste vier Tore bei Zeile 59 bis 62, die zweite das letzte bei Zeile 84. Steht ein Alien auf der Mitte, hält es alle fünf. Ein Tor ist ab Bild 15 von 30 begehbar, bis dahin zerdrückt es, was in der Türzelle steht.

**Schild** (`0x513b70`, `0x48e310`): sechs Strahlen in drei Höhen um und über das Quadrat x 47 bis 51, y 54 bis 58, das um die ersten Schalter liegt. Wer darin steht, verbrennt in jedem Takt. Er fällt, wenn ein Alien die erste Gruppe öffnet oder kein Alien mehr steht.

**Ausschnitt** (`0x40c350`: nur `A-16` und `B-16`; `0x40cbd0`, `0x4725b0`): Zellen mit der ersten Bodentextur gehören nicht zur Karte, und vor dem ersten Tor ist ab Zeile 63 nichts vom Boden zu sehen. Die kleine Karte zeigt dann ohne Rahmen nur den Boden dieser Zellen und die Wände bis Zeile 62 (`0x4730e0`). Die Kamera bleibt in den Spalten der Karte ihrer Zeile und bei Zeile 59 stehen (`0x409d10`, `0x52b634`). Öffnet die erste Gruppe (`0x513ce0`, `0x4766a0`), kommen die letzten Zeilen in 256 Bildern aus dem Schwarz (`0x476760`), die Kamera darf zwischen Spalte 22 und 55 bis Zeile 83. Start und Kartenmitte am Orakel verglichen (`scenarios/mission16.txt`): 5 % und 1 % der Bildpunkte weichen um mehr als 24 Stufen ab, am Start der Strudel.

**Alien-Kopf** (`0x4478e0`): zwei Raketen an den Seiten (`alien_rocket_spread`) und ein Fächer aus 17 Laserschüssen (`alien_laser_*`), einer nach dem anderen. Die Bolzen fliegen und sehen aus wie die des Laserkopfs (**Vereinfachung**).

**Alien-Rakete** (ROB-6300; `0x47e340` Takt, `0x47e100` Zeichnen, `0x47f690` Aufbau, `0x47e5d0` Spur; am Orakel mit `trace` und `tris` verglichen, `scenarios/alien.txt`):

- Sie fliegt mit `alien_rocket_speed` 30 und hat die Feuerkraft von `guided_rocket` (25), Reichweite 1,1 mal Abstand zum Ziel.
- Zwischen Takt 10 und 64 (`alien_min_timeout`, `alien_max_timeot`) schwingt sie wie die Werfer-Rakete, mit `alien_rocket_amplitude` 20 und der Phase (Alter - 10) * `alien_disp_scale` 6. Das Netz dreht sich dabei in die Flugrichtung (`+0x78`).
- Alle 6 Takte (`alien_rocket_shoot_every`), zuerst beim ersten, wirft sie eine kleine Rakete ab: Kurs bis 32 von 256 zu jeder Seite (`alien_rocket_shoot_spread` 64), Tempo und Feuerkraft von `alien_guided_rocket` (70 und 100), Reichweite 1,1 mal `small_alien_rocket_range` 1000. Sie gehört Spieler 3 und keinem Schützen: sie trifft jeden, auch den Schützen selbst (im ersten Takt liegt er in Reichweite, am Orakel 140 Trefferpunkte Schaden bei der ersten Salve), nur dem Alien-Fahrwerk schadet sie nicht.
- Mit Waffenbonus teilt sie sich nur beim Treffer auf einen Robo, nicht nach Zeit (**gelesen, nicht gemessen**).
- Rauch: 10 Orte, ein neuer alle 3 Takte (`alien_trail_update_every`), solange sie fliegt 100 breit mal 0,9 je Ort und mit Alpha 0x80 (`0x48b9d0`), danach wie beim Werfer. Schein: `flara5a`, 140 groß, 140 dahinter in Flugrichtung, 70 darüber. Boden und Robos leuchtet sie in `alien_trail_color` an.

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_sixteenth_missions_and_ends_the_campaign`): neben den Raketen der Aliens überlebt kein Robo, und das zweite Tor öffnet das dritte Alien selbst, wenn es auf dem mittleren Schalter steht. Acht Maschinengewehre auf dem dritten Fahrwerk warten deshalb erst unter den ersten Toren, dann links unten, und laufen alle mit einem Klick zur Superwaffe, sobald das dritte Alien auf die Schalter zukommt.

## Ende der Kampagne (aus `rr_soft.exe` GOG 1.08 gelesen)

Umgesetzt in `engine/game/game.cpp`, `films.cpp`, `credits.cpp` und `menu.cpp`, geprüft in `tests/test_credits.cpp` und `tests/test_game.cpp`.

- `aliens.avi` läuft vor der Einweisung in Mission 16 (`0x404580`, `0x4e40e0`), jede zweite Zeile ab y 60, Untertitel wie beim Vorspann.
- Die Türen nennen Mission 16 und das Ende mit eigenen Texten (`lang.ini` 508 und 509, `0x4113a0`).
- Ist Mission 16 gewonnen, folgen hinter den Türen `outro.avi` (`0x4e4460`) und dann der Abspann (`0x411230`), danach das Versteck mit eigenen Gesprächen (`pres_ending`, `advisor_ending`, `robo_ending`, `0x4d0600`). Für Seite b gibt es `pres_ending2`.
- Ist sie verloren, läuft `outro2.avi` (`0x4e47e0`, `0x4d39a0`), dann beginnt die Mission neu.
- **Abspann** (`0x5193f0`): die Zeilen aus `credits.dat` als 3D-Buchstaben (Modelle unter `credits/`, `0x5189e0`, `0x519130`) auf schwarzer Karte `credits`, dazu dreizehn Robos, die nach festem Drehbuch in Gruppen zwischen vier Ecken laufen und in die Mitte schießen (`0x518560`, `0x5178a0`). Eine Seite bleibt, bis kein Schuss mehr fliegt, mindestens anderthalb Sekunden. **Vereinfachung**: das Original wartet, bis kein Licht mehr brennt. Enter, Esc und Leertaste beenden ihn, P hält an. Mit dem Orakel verglichen (`g_level` auf 16 gesetzt, dann die Missionsfrage bejaht).

## Ton

Alles aus `rr_soft.exe` gelesen (ROB-6656), angehört ist nichts, die Testläufe sind stumm. Belege: `tests/test_sound.cpp`.

### Musik

Die Titel sind Spuren der CD, das Original spielt sie über MCI (`0x4e8488`). `0x4e8740` (Modus, Missionsnummer ab 0) wechselt sie und tut nichts, wenn der Modus schon läuft. Meldet MCI das Ende (`0x404b80`), entscheidet `0x4e8690`, wie es weitergeht. Die Nummern stehen in `adjust.ini`: `menu_track_no` 2, `first_game_track` 3, `last_game_track` 9.

| Bildschirm | Spur | Stelle |
|---|---|---|
| Logos, Intro und alle anderen Filme | keine, der Film stoppt die Musik | `0x4ebfb0` (Aufruf `0x4ec099`) |
| erster Start: Präsident und Wahl der Seite | keine | erst das Versteck setzt den Modus |
| Hauptmenü, Versteck, Professor, Briefing, Auswertung | 2, in Schleife | `0x4d13b0` |
| Mission | 3 + (Mission - 1) mod 7, danach die nächste, nach 9 wieder 3 | `0x4045cd` |
| Abspann | 8, in Schleife | `0x5193f0` (Aufruf `0x519447`) |

| Mission | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| erste Spur | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 3 | 4 |

- Eine verlorene Mission, die neu beginnt, behält die laufende Musik: der Modus ist noch derselbe.
- Ein Netzspiel beginnt mit Spur 3 (`0x411667`). Die Karten ohne Regeln im Teleporter nehmen dieselbe.
- Die Engine liest `MUSIC/Track02.ogg` bis `Track09.ogg` im Spielordner oder in `DATA`, wohin sie das Setup von GOG legt. Fehlen sie, bleibt es still, mit einer Zeile im Log. Von der CD selbst spielt sie nicht.
- **Lautstärke:** `MusicVolume` in `rrumble.ini` (Vorgabe 30) ist der Anteil am Regler der CD im Mixer, gleichmäßig von 0 bis 100. In der Engine `music_volume` in `roborumble.ini`.

### Stimmen

**Es gibt keine.** `WAV.PAK` hat 89 Klänge, alle in `wav/`, keiner ist Sprache. Keine Zeile der elf `.dlg` nennt einen Klang, und `0x51c6f0` lädt nur die Effekte. Die Figuren sprechen allein im Text.

### Klänge ohne Ort

`0x51b3b0` (Nummer, Lautstärke, Panorama, Schleife). Lautstärken sind Hundertstel Dezibel, wie DirectSound sie nimmt. Dazu kommen `sound_fx_volume` (-100) und der Regler der Effekte. Klingt derselbe noch, beginnt er von vorn. So klingen Menü, Bauschirm, Befehle, Meldungen und Wetter. Leiser sind `teksty` am Fortschritt des Baus (`scanner_volume`, -500) und der Regen (`rain_volume`, -300).

Der Regler (`SoundFXVolume`, Vorgabe 95, `0x51d6d0`) nimmt 2^((1300 - 13 · Wert) / 100) weg, der Exponent ganzzahlig: 95 kostet 0,01 dB, 30 kostet 5,12 dB, 0 kostet 81,92 dB. In der Engine `sound_volume` in `roborumble.ini`.

### Klänge mit Ort

`0x51b860` startet sie, `0x51b1cc` rechnet Lautstärke und Panorama, in jedem Bild neu (`0x51bd40`).

- **Lautstärke:** min(0, 200 - d² · 0,00015 · 1,2) mit d als Abstand zum Kamerapunkt in seiner Höhe. In der Entfernung 1000 also voll, bei 2000 fehlen 5,2 dB, bei 4000 26,8 dB. Unter -4000 schweigt ein Klang, über -3000 kommt er wieder (`sound_attenuation`, `sound_stop_volume`, `sound_start_volume`).
- **Panorama:** `sound_pan_level` (-5000) mal dem Anteil, um den der Ort vom Auge aus rechts liegt. Bei DirectSound macht ein negativer Wert links lauter: **das Original vertauscht die Seiten.** Was rechts im Bild liegt, kommt von links. `reverse_stereo` in `adjust.ini` dreht das um, in der Engine die gleichnamige Einstellung; Vorgabe ist das Original.
- `0x51ba60` bindet einen Klang an etwas, das sich bewegt: Raketen, Kugeln des Infectors, Seelen.
- Solange die Einstellungen offen sind, schweigen sie.

| Klang | Wann und wo | Stelle |
|---|---|---|
| der des Kopfs | beim Schuss am Robo | oben |
| `expl_big` | ein Robo wird zerstört | `0x43c42b`, `0x440083` |
| `expl_bas` | eine Basis verliert eine Stufe, beim Fall zweimal | `0x41e4b7`, `0x41e893`, `0x41e8f1` |
| `bounce` | ein Trümmerteil setzt mit Tempo 1 oder mehr auf | `0x48cda4` |
| `ricoch1`, `ricoch2` | am Opfer der Chain Gun, 35 Takte nach dem Treffer, je Takt 1 zu 20 | `0x43a60d` |
| `luski` | danach einmal | `0x43a513` |
| `liquid` | ein Robo am Boden kommt aus dem Trockenen in Wasser oder Säure | `0x43a965` |
| `colision` | Magnetkopf trifft einen Robo (am Schützen), Geworfener prallt auf | `0x446b5f`, `0x497221` |
| `forcest` | ein Kraftfeld entsteht, an beiden Robos | mit jeder neuen Verbindung |
| `nuke` | auch bei jeder Bombe der verstärkten Nuke | `0x49d2b4` |
| `scanner` | ein Robo wird fertig: der eigene ohne Ort, andere an ihrer Basis | `0x4789d9` |
| `money` | die Seele beginnt zu wachsen, geht mit ihr mit | `0x4f480f` |
| `gate`, `but-on`, `but-stop` | Tor setzt sich in Gang, Schalter gedrückt, losgelassen (der des Ventilators nur losgelassen) | `0x4a94a8`, `0x4eabbd`, `0x4eab60`, `0x4eb45c` |
| `air-in`, `air-out`, `steam` | Pumpen (`11ani`, `11still`) und Dampf (`AIR-SMOK`) im Takt aus `obstcls.ini` | `0x4a8201`, `0x45d900` |

- **Treffer und kleine Explosionen sind stumm:** ihr Klang `0x34` wird nie geladen, ebenso die der Beine.
- **Hindernisse:** ein Klang beginnt, sobald (Bild + `soundStartFrame`) durch `soundFrameCnt` teilbar ist, mit `soundAttenuation` als Lautstärke. Die Ventilatoren (`18ani`, `19ani`) haben keine `soundFrameCnt` und bleiben stumm. Gleiche Hindernisse, die alle bis 2000 auseinanderliegen (`static_sound_identity_dist`), klingen einmal in ihrer Mitte (`0x4a6570`).
- **Angenommen:** ein Takt je Bild auch für den ruhenden Teil der Pumpe; das Original zählt dort jedes zweite gezeichnete Bild.
- **Nicht nachgebaut:** `throwmin` der fliegenden Mine, die es in der Engine nicht gibt.
- Filme behalten ihre eigene Lautstärke. **Angenommen**, das Original spielt sie über Video für Windows.

## Scheinwerfer (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen, ROB-5531)

Umgesetzt in `engine/game/preview.cpp` (`spot_lights`, `flashed`), geprüft in `tests/test_mission.cpp` (`spotlights_light_the_floor`). Adressen und Zahlen sind gelesen, **angenommen** ist gekennzeichnet.

Ein bewegtes Modell mit `spot` im Namen ist ein Scheinwerfer (`0x4a6900`), die Ziffer wählt die Art (`0x4a7140`). Jeden Takt wirft er Licht (`0x4a9b80`): Flecken auf den Boden und Lampen auf das, was in der Nähe steht. **Er selbst und sein Strahl werden nie gezeichnet:** seine Zeichenfunktionen (`0x4a9b10`, `0x4a9b30`) malen nur das Standbild, das bewegte Modell dient nur der Trefferprüfung (`0x4a8690`). Die Orakelbilder zeigen auch keinen Strahl.

| Art | Klassen in Karten | Licht |
|---|---|---|
| `SPOT1` | Missionen 3, 4, 10 und andere | ein Fleck und eine Lampe wandern: der Eckpunkt des Modells mit dem kleinsten z (`0x4aa1e0`, Markerdreiecke zählen mit) im Bild `(Bildzähler/2 + spot_frame_disp) % Bilder`, mal `loadScale`, um die Drehung der Zelle gedreht (ohne den Winkel der Klasse), plus Zellmitte und `disp`. Farbe `spot_flash_color`, Werte `spotlight_*` |
| `SPOT2` | 15, b-07, dm3, dm9 | ein Fleck auf Zellmitte plus `disp`, vier Lampen auf einem Kreis mit `spot4_radius`, Winkel `(Bildzähler/2 + spot4_frame_disp) * 256 / Bilder` in 256 je Kreis, je 64 versetzt. Farbe `spot4_flash_color`, Werte `spot4_*` |
| `SPOT3` | 4, 7, 8 und andere | ein Fleck und eine Lampe auf Zellmitte plus `disp`, sie pulsen: `spot3_flash_color * v / 256` mit `v = spot3_amplitude * sin + spot3_start_val`, Sinusindex `(Bildzähler * 2) & 127` bei 256 je Kreis (Periode 64 Bilder, nie ganz dunkel). Werte `spotlight_*` |
| `spot4` | keine | vier Flecken und vier Lampen mit `big_spot4_*`, nicht nachgebaut |

Die Lampen hängen `spotlight_level` (`spot4_level`) über dem Boden. `spot3_color`, `spot4_color`, `big_spot4_color`, `spot_color`, `spot_width` und `spot_alpha` werden aus `adjust.ini` geladen und nirgends gelesen, die Farben kommen aus den Werten mit `_flash_color`.

**Bodenfleck** (`0x4a4230`, Tabelle `0x4a3fa0`, `spots.cpp`, dieselbe Funktion wie beim Bodenlicht der Schüsse): jede Ecke des Bodens im Umkreis von 640 bekommt `Farbe * t / 256` dazu, `t = 255 * (1 - Abstand/640)`, mit dem Ort des Flecks auf 50 abgerundet. Die letzten zwei Eckenreihen am fernen Rand der Karte (x und y) bleiben dunkel: jede Zeile und Spalte endet vor der letzten, die der Blick erreicht, und die liegt höchstens eins vor dem Kartenrand. Ein Roboter liest dieses Licht an seinem Ort mit (`0x43cd85`), er nimmt also die Farbe des Flecks an.

**Lampen** (`g_lights` `0xa77640`): Hindernisse, bewegte Teile und Roboter summieren sie an **einem Punkt** je Körper in sechs Seiten (`0x4029e0`, `0x403340`, `0x4a7cb0`, `0x4a8130`, `0x43d4b0`). Bei stehenden Hindernissen ist der Punkt die Mitte der Box je Teil über alle seine Ecken (`0x4082d0`). Jede Ecke nimmt davon **eine** Seite, ungewichtet: die der größten Komponente ihrer Normale, bei Gleichstand x vor y vor z (`0x4084b4`, Byte `+0x1f`). Verschweißte Ecken teilen sich die Seite der ersten Ecke des letzten Objekts der `.map` (`0x4041b0`; dass die Liste der Hindernisse in dieser Reihenfolge läuft, ist **angenommen**). Bewegte Teile und Roboter verteilen das je Ecke nach der Normale.

**Vergleich** (`scenarios/spots.txt`, 2026-12-23): im mittleren Bildstreifen (Zeilen 120 bis 440) weichen in Mission 8 0,1 bis 0,85 % der Bildpunkte um mehr als 24 Stufen ab (am Start 2,6 %), in Mission 4 0,3 bis 1,2 %, die Ansichten des wandernden `SPOT1` eingeschlossen (dafür dasselbe Szenario mit den Klicks 564,101 und 578,101 auf die kleine Karte). Beide Renderer liefern dieselben Bilder.

## Werkzeuge

```sh
uv run --no-project python -I tools/pak.py extract <Spielordner>/DATA/DATA/PAK .tmp/pak
uv run --no-project python -I tools/formats.py .tmp/pak
uv run --no-project python -I tools/render_map.py .tmp/pak a-01 .tmp/a-01.png
uv run --no-project python -I tools/test_pak.py
uv run --no-project python -I tools/test_formats.py
```

Die Werkzeuge, die Spieldaten lesen, setzen sich über `tools/guard.py` eine harte Speichergrenze. Entpackte Spieldaten bleiben lokal.

# Licht, Schatten und Missionsansicht

Part of [exploration.md](../exploration.md).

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
- Geschwindigkeit: ein Bild der Mission hat wegen der Zeilenstreifen rund 150 000 Ecken. Im Testlauf (mit Zurücklesen) rund 65 ms je Bild in Software (davor 60) und 62 ms mit Direct3D 9 (davor 77). Direct3D rechnet die Ecken dafür auf der Grafikkarte, ohne diese Fähigkeit dauert es rund doppelt so lang. Diese Zahlen sind von Dezember 2026 vor ROB-6729; aktuelle, getrennt nach Vorbereiten und Zeichnen: [architecture.md](../architecture.md#where-the-time-of-a-picture-goes).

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

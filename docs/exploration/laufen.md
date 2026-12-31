# Laufen und Roboter im Bild

Part of [exploration.md](../exploration.md).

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

**Befehl.** Ist die Zielzelle besetzt, gilt die nächste freie im Umkreis (`seek_if_occupied_range`). Von den freien Zellen eines Rings nimmt das Original die mit den wenigsten Schritten entlang der Achsen zum Robo (`0x449940`, `0x4490fc`). Die Engine tut das erst ab Terraflux 3, in den Missionen davor misst sie vom Ziel aus. Findet sich zu ihr kein Weg, wird nur noch in weiteren Ringen gesucht. Die Suche des Spielerbefehls übersieht Robos, und 60 Takte später wird der Weg einmal neu gesucht.

**Schritt.** Je Takt dreht der Robo um höchstens `TurnSpeed` (256 = Vollkreis), läuft erst, wenn die Richtung auf 1 stimmt, und kommt `WalkSpeed` weit, im Wasser halb so weit. Der Zielwinkel wird gerundet, mit 1/pi = 0,31831015504887655. Angekommen ist er, wenn der Abstand zum Quadrat unter 50 ist. Nach sechs Zellen wird neu gesucht, wieder ohne Rücksicht auf Robos.

**Robos im Weg.** Ein Robo besetzt beim Schritt Start, Ecke und Ziel. Hinter einem laufenden wartet er bis zu 200 Takte (`angry_when_see_moving`), sonst sucht er einen Weg um die Robos herum. Nur diese Suche beachtet Robos (am Maschinencode von `0x449940` geprüft). Steht einer auf dem Ziel, endet der Weg daneben.

**Platz machen** (`0x44b910`, „Making available point“). Ist der Umweg um mehr als 3 Zellen länger als der Rest des alten Wegs (`assume_better_route_param`) oder gibt es keinen, bittet der Robo den stehenden eigenen auf der nächsten Zelle zur Seite. Der nimmt die erste freie Zelle oben, unten, links oder rechts. Nicht in Frage kommen die Zelle des Bittenden und bei schrägem Schritt die beiden Ecken. Ist keine frei, bittet er selbst einen eigenen Nachbarn und rückt nach. Macht niemand Platz und gibt es keinen Umweg, bleibt der Robo stehen. Wer Platz gemacht hat, geht nach 120 Takten im Stand zurück (`initial_return_timeout` 150, `try_return_below` 30), solange seine alte Zelle frei und benachbart ist, und gibt nach weiteren 30 Takten auf.

**Fertiger Robo.** Er erscheint auf einer der 16 Zellen im Abstand zwei um die Basis, gezogen mit `z = (z * 0x33161 + 0x427) & 0xffff`, `z & 15`. Ist sie besetzt, zieht er im nächsten Takt neu. Er läuft nicht von selbst los.

## Roboter im Bild (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel gemessen)

Umgesetzt in `engine/game/mission.cpp`.

**Aufbau (belegt am Bild).** Die Beine stehen am Ort des Robos, die Waffe (erstes Animationsbild) sitzt auf der ersten höchsten Ecke der `.msh` der Beine, so wie das jeweilige Animationsbild sie bewegt, dazu `PivotZ` beider Teile, das nach unten zählt (`0x43f6f0`; nur die zielsuchende Rakete und Kopf 16 haben eins, die Engine hob sie bis ROB-6645 an). Die Matrix eines Objekts in der `.msh` ist seine Lage im Editor, ein Eckpunkt geht durch ihre Umkehrung in das Objekt: je Zeile durch das Quadrat ihrer Länge. Länger als 1 sind Zeilen bei den 4 Beinen (bis 1,68) und beim Boden des Würfels (0,81); die Engine hatte bis ROB-5498 mit der Länge malgenommen und die 4 Beine zu hoch gezeichnet (am Orakel belegt). Wie bei den Strudeln werden x und y vertauscht und jedes Modell auf seinen tiefsten Punkt gestellt, dann dreht es um (Blickrichtung + 128) * 2 pi / 256. Die Farbe des Spielers steckt in den Texturen der Teile (eigene rot, Gegner grün). `LoadScale`, `PivotZ`, `ShopLoopBegin` und `ShopLoopEnd` kommen aus `reflux.ini`.

**Höhe (belegt am Speicher).** Alle Robos von A1 haben z = -10, das z der Exe zeigt nach unten: sie stehen 10 über dem Boden. Ohne diese 10 lag das Bild um 4 Pixel daneben.

**Licht (aus der Exe).** Das Licht des Bodens unter dem Robo (bilinear aus den Ecken der Zelle) mal `robot_static_light_mult` (0,7) plus `robot_ambient` (10), eine Farbe für den ganzen Robo. Dazu addiert das Original farbiges Licht aus sechs Richtungen für Schüsse und Explosionen (siehe „Kämpfen im Bild“ (`kampf.md`)). Einen Schatten wirft ein Robo nicht: der Boden um ihn ist mit und ohne Robo gleich.

**Animation (belegt, 257 Zeilen des Protokolls).** Gezählt wird in halben Bildern: ein Takt Laufen zählt 2, ein Takt, der die Richtung ändert, 1. Das Bild ist die aufgerundete Hälfte. Nach dem ersten Durchlauf wiederholt sich `ShopLoopBegin` bis `ShopLoopEnd - 1`. Im Stehen bleibt das Bild stehen, der nächste Befehl zählt dort weiter.

**Erscheinen (aus der Exe, am Orakel gemessen).** 768 ms lang nach seiner Erzeugung (Zeitstempel bei Robo+0x250, abgefragt ab `0x43d853`) ist ein Robo nur ein Leuchten: seine Farbe wird wie beim Strudel mit dem Bild verodert (`0x4e5d60`), in 16 Stufen der Palette, ohne den Tiefenpuffer zu beschreiben. Die Stufe kommt aus dem Alpha `a` des Zeichenaufrufs und ist `a >> 5`, ab 128 plus 8, also 0 bis 3 und dann 12 bis 15. Gezählt wird `t` = Millisekunden / 8:

| `t` | Bild |
|---|---|
| 0 bis 31 | der Robo mit seinen Texturen, `a = 8t` |
| 32 bis 63 | der Robo voll, darüber noch einmal alle seine Flächen mit der Textur, die zuletzt gebunden war (die der letzten Fläche der Waffe), `a = 8 (t - 32)` |
| 64 bis 95 | nur noch diese zweite Lage, `a = 760 - 8t` |
| ab 96 | der Robo, wie ihn der Boden beleuchtet |

Das Leuchten ist nur Bild (ROB-5977): ein gebauter Robo läuft, feuert und klappt sofort auf. `Robot::tick` (`0x439f80`) fragt den Zeitstempel nicht, die Spiellogik liest ihn nirgends. Der frühe Ausstieg bei `0x439fc5` gilt dem Zähler bei Robo+0x3a0: ein neuer Robo beginnt bei 0 (`0x439c32`), gesetzt wird er beim Einfrieren (`0x493a5a` mit `freeze_timeout`, `0x495cb3` mit `nitro_timeout`, je 600 Takte, siehe „Nitrogrenade“ (`computer-und-missionsende.md`)). Am Orakel gemessen: ein gleich nach dem Bau befehligter 2-Bein-Robo läuft 31 Bilder (516 ms) nach seiner Erzeugung los; ein Würfel (`scenarios/cube.txt`, die Zelle nördlich vorher mit `copy 8a19bc 8a09bc` geräumt) zählt vom ersten Bild an herunter.

Ein eigenes Modell gibt es dabei nicht. Der Zähler bei Robo+0x3a5 gehört zum Würfel-Chassis (siehe „Würfel-Chassis“). Abgewandte Flächen gibt das Original nicht an den Rasterizer, geprüft mit der Flächennormale gegen eine Blickrichtung je Modell. Bei deckendem Zeichnen fällt das nicht auf, beim Verodern schon, deshalb sortiert die Engine sie für diesen Effekt aus.

**Vergleich Erscheinen** (`scenarios/appear.txt` gegen `appear-1` bis `appear-4` aus `tests/test_mission.cpp`, Ausschnitt 88 x 118 um den Robo): Ort, Umriss, Farben und Verlauf stimmen. Bei 213 ms weichen die Pixel im Mittel um 13 von 255 ab (vor ROB-5436, mit gespiegeltem v, um 21). Ohne Versatz und Farbstich; 293, 480 und 720 ms sind seither nicht neu gemessen. Die große Zahl kommt aus der Texelwahl (siehe „Missionsansicht“ (`grafik.md`)): beim Verodern mehrerer Lagen ändert jeder andere Texel Bits. Weitere Unterschiede: die Engine zählt in Spieltakten zu 27 ms statt je Bild in Schritten von 8 ms, und die Startrobos aus `.ir` erscheinen ohne den Effekt (die Exe unterscheidet hier nicht, ob man ihn beim Laden je sieht, ist nicht gemessen).

**Vergleich** (`scenarios/robots.txt`, Aufnahmen `07-built`, `10-walked`, `12-enemy` gegen `robots-built`, `robots-walked`, `robots-enemy` aus `tests/test_mission.cpp`): die Robos liegen ohne Versatz auf denen des Originals, beim gelaufenen Robo weichen die unteren Beine im Mittel um 1,9 von 255 ab. Beide Renderer liefern dieselben Bilder.

Unterschiede:

- Die Höhe ist fest 10. Ob sie im Wasser dem Boden folgt, ist nicht gemessen.
- Einzelne Texel weichen ab wie im übrigen Bild (ganzzahlige u und v der Modelle, siehe „Missionsansicht“ (`grafik.md`)).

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

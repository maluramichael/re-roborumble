# Kämpfen

Part of [exploration.md](../exploration.md).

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
| Eraser (10) | drei Geschosse zu `fp:27` | 1399 | siehe unten | 30 je Schritt, Bogenflug, siehe „Alien-Boni, Eraser und Caterpillar“ (`computer-und-missionsende.md`) |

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

**Einschlag und Zerstörung.** Eine Rakete platzt, wo sie endet, als Feuerball (`effect/bigjebut`, 14 Bilder zu je 3 Takten). Auch Laserbolzen, Puls und Eraser-Geschoss platzen so auf jedem Robo, den sie treffen (`0x489fa0`: Schaden, dann `0x45fdac`, Explosion Typ 7, Größe 60): am Robo, bis 99 zur Seite, 70 über seinem Waffensitz (`robot+0x384`). Bolzen und Puls platzen ebenso am Hindernis (`0x48919e`, Methode `0x489f50`). Ohne diesen Feuerball sieht man die Laser des Rechners kaum (ROB-5581). Auch jeder Treffer auf einer Basis platzt, siehe „Hauptbasen“ (`bedienung.md`). Der verstärkte Laser schießt statt der Bolzen zwei stehende Strahlen, siehe „Dauerstrahl“.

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

**Ton (aus der Exe).** Die Köpfe spielen beim Schuss (`0x51b860`): Chain Gun `wa-chain`, Rakete `wa-rockt`, Heatguided `wa-heat`, Minenleger `wa-mine2`, Oiler `wa-oiler`, Magnet `magnetic`, Laser `wb-laser`, Puls `wb-pulse`, Eraser `wb-erasr`, Buzzer `buzzer`. Wie laut und von welcher Seite, steht im Abschnitt „Ton“ (`ton.md`). Aufrufstellen in der Reihenfolge der Liste: `0x444e85`, `0x47f84c`, `0x47d1ac`, `0x4474df`, `0x494182`, `0x4469db`, `0x491ed1`, `0x49304b`, `0x4a2e98`, `0x49ffb2`. Angehört ist es **nicht**, die Testläufe sind stumm.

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
| Spur des Infizierers | `0x48bd20` | `fire_trail3_size` 30 | `smokea` | ja (ROB-6175), siehe Mission 15 (`missionen.md`) |
| Schein der Rakete der Aliens | `0x47e100` | `alien_rocket_glow_size` 140 | `flara*` | ja (ROB-6300), siehe „Alien-Rakete“ (`missionen.md`) |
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

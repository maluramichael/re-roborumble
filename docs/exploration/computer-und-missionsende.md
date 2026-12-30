# Computergegner, Alien-Boni und Missionsende

Part of [exploration.md](../exploration.md).

## Der Computergegner (aus `rr_soft.exe` GOG 1.08 gelesen, Teile am Orakel gesehen)

Umgesetzt in `engine/game/ai.cpp`, `world.cpp` und `combat.cpp` (ROB-5457, ROB-5458), nur für die Missionen 1 bis 3 der Red Star. Jede Mission hat eigenen Code: Aufbau über die Tabelle `0x52f4f0`, Takt über `0x52f420`.

**Takt** (`0x47baf0`): alle 3 Takte (`computer_ai_every`). Zuerst geht der Bauauftrag, den die Mission beim letzten Mal gewählt hat, in die Produktion (`0x4b1e90`), sobald das Geld reicht. Dann läuft der Code der Mission.

**Bauen des Rechners.** Geprüft werden nur Geld und Basis (`0x4b1d0c`), nicht die angebotenen Teile. Preis mit Booster (`0x4b1c64`): ohne nichts, Nummer 0 bis 5 kosten 50, Nummer 6 kostet 300, 7 und 8 kosten 150; die Engine rechnet dieselben (`World::cost`). Bauzeit wie beim Spieler, in den Missionen 10, 14 und 15 kürzer (`0x4b1d5c`, Abschnitt „Bauen“ (`bauen.md`)). `computer_prod_time` wird geladen und nie gelesen.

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

**Ende der Mission** (`0x479a20`, `0x47b980`): ein Spieler ist erst draußen, wenn er weder eine Basis noch einen lebenden Robo hat. Ist der Mensch draußen, ist die Mission verloren; sind alle anderen draußen, gewonnen. Mission 1 ist zusätzlich mit dem dritten verlorenen Robo verloren (`Spielwissen` bestätigt), die der Terraflux mit dem zweiten ([terraflux.md](../terraflux.md)). Mission 4 entscheidet im Code ihres Computergegners (unten), die Sonderregeln der übrigen Missionen (`0x47b980`) sind **nicht gelesen**.

**Vereinfacht:** Der Speed-Booster wirkt (zwei Schritte je Takt, siehe „Laufen“ (`laufen.md`); Jet Car geht damit 12 je Takt), wird wie im Original nicht gezeichnet. Ein Wachposten, auf dem ein Robo steht, wird nach dem nächsten Ziehen erneut angelaufen.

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

- Ziel (`0x445b00`): nur Robos, die laufen oder direkt neben dem Schützen stehen (mit Weapon-Bonus jeder). Eine Sichtlinie zu Robos prüft er nicht (`0x445d70`), zu Basen dieselbe wie alle Köpfe (siehe „Zwei Sichtprüfungen“ (`kampf.md`)).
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

**Abrechnung (aus der Exe, `FUN_004d39a0`).** Die Rekorde stehen je Mission in `hiscores.dat` (Sekunden, Effizienz in Prozent, Stufe der Basis); das Original überschreibt sie nie. Je Wertung gibt es $3 000 000 für besser als der Rekord und bei Effizienz und Energie $1 000 000 für gleich. Die gleiche Zeit bringt nichts: `0x4d3a23` verlangt zuerst eine kürzere und fragt erst danach nach der gleichen (am Orakel bestätigt, `terraflux-report.txt`):

| Wertung | Wert |
|---|---|
| Zeit | Sekunden seit Beginn der Mission |
| Effizienz | (gebaute minus verlorene) mal 100 durch gebaute, 0 ohne Robos; die Startrobos zählen als gebaut |
| Basisenergie | Stufe 0 bis 3 der eigenen Basis, 0 ohne Basis (Red Star 12, Terraflux 11 und 12) |

Eine weitere Belohnung für die Mission gibt es nicht. Die Zahlen des Tages: Lebensdauer je Robo in Sekunden (Höchstwert als Minuten, Kleinstwert ohne 0 als Sekunden), meiste Abschüsse eines Robos, abgegebene Schüsse je Seite.

**Spielstände.** Das Original schreibt `save.<Platz>` verschlüsselt (32 KB, erstes Byte die Länge des Namens). Die Engine liest und schreibt diese Dateien **nicht**, sondern eigene `rr-save<Platz>.txt` neben dem Programm mit Seite, Kontostand und den Variablen der Gespräche.

Vermutet, angenähert oder offen:

- Die Engine misst die Zeit in Spielbildern (60 je Sekunde) bis zur Entscheidung, das Original mit der Uhr.
- Ein Schuss zählt je Auslösen der Waffe; wie das Original bei zwei Raketen zählt, ist **nicht geprüft**.
- Vor dem eingegebenen Namen zeigt das Original ein „-“, dessen Bedeutung unklar ist; die Engine zeigt keines.
- Der Ton der Türen (`wav/door.wav`) ist nach dem Namen gewählt.

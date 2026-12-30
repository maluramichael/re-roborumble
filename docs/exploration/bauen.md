# Bauen, Boni und Basis-Ausbauten

Part of [exploration.md](../exploration.md).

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

Terraflux: [terraflux.md](../terraflux.md). Mission 1 und 2 sind umgesetzt. Offen: von den Missionsfunktionen ab Mission 3 sind nur Mittel, Teile und die Eingriffe an den Basen umgesetzt, nicht die Rechnergegner, Ziele und Sonderregeln (z. B. die zusätzlichen Roboter in 8, die sich erholende Basis in 14).

## Baubildschirm (aus `rr_soft.exe` GOG 1.08 gelesen und am Orakel verglichen)

Umgesetzt in `engine/game/shop.cpp`.

**Öffnen und Schließen.** Die Leertaste öffnet ihn, solange die eigene Basis steht. Leertaste oder rechte Maustaste schließen, Esc ebenso (**angenommen**). Die Fertigung läuft weiter, während er offen ist (am Bild: der erste bestellte Robo steht direkt nach dem Schließen da).

**Plätze.** Acht für Waffen links, acht für Beine rechts, je mit Rechteck im 640x480-Bild, Lage des Modells, Abstand und Neigung aus einer Tabelle der Exe. Die Brennweite ist quer die Breite des Rechtecks, hoch 5/4 seiner Höhe. Platz n zeigt bei Red Star Teil n, bei Terraflux Teil 8 + n (siehe [terraflux.md](../terraflux.md#the-build-screen)).

**Robo in der Mitte.** Er steht am Ort, den die gewählten Beine in ihrem eigenen Platz haben, 67 tiefer, in einem eigenen Rechteck. Ein Klick darauf oder Enter bestellt.

**Drehung und Animation.** Ein Zähler, je Bild um 1: die Blickrichtung (256 = Vollkreis) und das Animationsbild zwischen `ShopLoopBegin` und `ShopLoopEnd` (ohne Eintrag 1 und 30, im laufenden Original aus den Teiletabellen `0xa87658` und `0xa876ac` gelesen, +0x4c und +0x50). Er beginnt beim ersten Öffnen bei 0 und wird nicht zurückgesetzt. Die Bilder des Originals passen mit 8 bis 268 Bildern nach dem Öffnen ohne Versatz.

**Licht.** Je Ecke, aus sechs Richtungen: die Anteile der Normale (Länge 15) zu den hellen Seiten werden addiert (v), dazu kommt `17 * v` je Farbkanal, ab v = 15 volles Weiß. Die hellen Seiten sind am Bild bestimmt (in den Achsen der Engine -x, -y und oben). Darunter liegt im Original, was die Mission zuletzt gezeichnet hat; die Engine nimmt ein festes Grau von 100 (**angepasst**). Die Normalen rechnet die Engine aus den Flächen, Ecken am selben Ort teilen sich eine (**angenommen**).

**Anzeigen.** Zwei Klammern um das gewählte Teil in der Farbe des Spielers (`0xb9a098`, rot für Spieler 1, grün für Spieler 2), 1 Pixel auseinander (`double_sel_frame`), gebaut für die ersten zwei Plätze jeder Seite. Beim Bestellen steigt eine rote Linie mit 8 Pixeln je Bild durch die Mitte, und „Robo bestellt" (lang 560, ohne Geld 561) schreibt sich Buchstabe für Buchstabe. „Preis" und „Geld" darunter. Unten die Tippzeile: beim ersten Öffnen lang 602, beim zweiten 605, mit blinkendem „TIP" (30 Bilder an, 30 aus). Zeiger `effect/mouse.pcx`.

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

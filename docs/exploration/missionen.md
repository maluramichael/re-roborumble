# Die Missionen

Part of [exploration.md](../exploration.md).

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
- **Nicht nachgebaut:** die Anzeige an einer verminten Basis und die fliegende Mine mit Weapon-Bonus (`0x4f3a90`), weil keine Mission bisher beides hat. Die Anzeige am verminten Robo steht bei den Sprites in `kampf.md` (ROB-6090).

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

**Vergleich** (`scenarios/mission7.txt`, Testfall `missions_7_and_8_draw_their_views`, 2026-12-20): abweichende Bildpunkte in Mission 7 am Start 14,6 % und am Tor 13,6 %, in Mission 8 am Start 9,6 % und bei der Gruppe 12,7 %; zum Maß: Missionen 5 und 6 7,5 bis 21,6 %. Sichtbar sind die Phase des Strudels, die Hinweiszeile und Wasser und Säure. Die Ansicht mit einer Gruppe in Mission 8 ist nur nach Augenmaß verglichen (andere Würfel). Die Renderer sind in allen Bildern gleich. Das Licht der Scheinwerfer fehlte damals, es kam mit ROB-5531 dazu (`grafik.md`, „Scheinwerfer“).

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

**Mit dem Autopiloten** (`autopilot_wins_the_ninth_to_twelfth_missions`, nur Maus und Tastatur, aus dem Spielstand nach Mission 8): vor Mission 7 kauft er beim Professor zwei Basisverbesserungen, vor Mission 9 drei weitere. In Mission 9 baut er zuerst einen Lenkraketenwerfer auf der Spinne mit dem Booster Feuerkraft, den er vorher beim Professor kauft. Der holt Verteidigungs-, Tempo- und Waffenbonus, belagert dann die Basis des Rechners und wartet schwer beschädigt nördlich der eigenen Basis, bis ihn die Welle einer eigenen Basisstufe heilt. (Der Ausbau „Explosion heilt“ dafür fehlt seit ROB-7720: Mission 12 zahlt ohne Basis 2 Mio. weniger, das Geld geht in die Erfindungen vor Mission 15.) Daheim halten höchstens zwölf Ölwerfer Posten um die Basis: Öl tötet nicht, mit mehr davon enden die Partien nicht. Alles Weitere sind Raketenwerfer, die zu dritt losziehen. Mit diesem Ausbau gewann das 49 von 64 Startzeitpunkten (0 bis 63 mal 7 Frames gewartet), ohne ihn ist nur der Startzeitpunkt 0 geprüft. Vorher waren es 25 mit Neuladen nach jeder Niederlage; jetzt spielt der Test den Startzeitpunkt 0 ohne Neuladen. Gemessen dazu: der Rechner belagert die Basis des Menschen aus 8 bis 10 Zellen; die Welle einer Basisexplosion reicht rund 17 Zellen und trifft damit die eigene Heimwache, aber nicht die andere Basis (25 Zellen entfernt). Mission 10 gewinnen Raketenwerfer auf Amphibien, die geradeaus durchs tiefe Wasser gehen.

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

**Regen und Gewitter** (Mission 5, `enable_rain`). Wie beim Schnee zeichnet nur `rr_dx5.exe` (und `rr_glide.exe`). `enable_rain` (`0xcf5ae4`) setzen genau zwei Aufbauten: Red Star 5 (`0x4fc3b0`, in `rr_soft.exe` `0x4f8910`) und Mission 8 der zweiten Kampagne (`0x50c760`, `rr_soft.exe` `0x508cc0`). Gelesen sind Takt `0x4f2b10`, erste Tropfen `0x4f46c0`, Nachschub `0x4f5550`, Bild `0x4f2fe0` und `0x4f38a0`, Lader `0x4f4000`, Gewitter `0x4f90b4` und `0x4f91c0`; umgesetzt in `engine/game/rain.cpp`, geprüft in `tests/test_rain.cpp`.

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

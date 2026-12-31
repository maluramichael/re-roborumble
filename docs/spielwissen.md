# Robo Rumble: Spielwissen

Stand 18.12.2026. Alles in eigenen Worten. Nichts davon wurde im Spiel nachgeprüft.

## Quellen

| Kürzel | URL |
|---|---|
| H | Handbuch: https://archive.org/download/robo-rumble/RoboRumble_djvu.txt (OCR-Text) |
| M | Steam-Walkthrough: https://steamcommunity.com/sharedfiles/filedetails/?id=779093375 |
| I | Igromania: https://www.igromania.ru/article/507/Rukovodstvo_i_prohozhdenie_po_'Roborumble'.html |
| AP | RoboRumbleAP: https://github.com/Crownmuri/RoboRumbleAP (`apworld/roborumble/data.py`, `logic.txt`, `patch/src/`) |
| R | Demo-Readme: https://discmaster.textfiles.com/view/2850/Software%20of%20the%20Month%20Club%201998%20July.iso/pc/GAMES/3Dfx/RRUMBLE/Readme.txt |
| G | GOG: https://api.gog.com/products/1947156754?expand=downloads,changelog |
| S | Steam: https://store.steampowered.com/app/420970/ |
| P | Projekt selbst: `docs/exploration.md` (an den Spieldateien geprüft) |

## Rahmen

- 2082, Mars: Eine Alien-Kanone zielt auf die Erde, zwei Waffenfirmen kämpfen um den Auftrag. [H]
- Firepower (im Code "Red Star") und Brainpower ("Terraflux"). [H, AP]
- Je Seite 15 Missionen plus eine Alien-Mission als 16. [AP, M, P]
- Das Menü ist ein Gespräch mit Figuren: Robo, UN-Vertreterin, Spion, Berater, Professor. [H, P]

## Teile

### Waffen [H, I; Zuordnung AP]

| Firepower | Wirkung | Brainpower | Wirkung |
|---|---|---|---|
| Chain Gun | billig, Dauerfeuer, nicht abblockbar | Laser | billig, schwach |
| Rocket Launcher | zwei ungelenkte Raketen, lädt langsam | Pulse Gun | durchschlägt Robos, stoppt an Wänden |
| Homing Missile | sucht auch um Ecken, langsam, ausweichbar | Eraser | schießt durch Wände, trifft nur Bewegte (Stehende nur ganz nah) |
| Mine Spreader | heftet Ladung an, Explosion nach 30 s | Buzzer | sehr kurze Reichweite, im Wasser Flächenwirkung |
| Oiler | 30 s festkleben, kein Schaden | Nitrogrenade | 30 s einfrieren (auch Wasser), ein Treffer zerstört dann |
| Magneton | schleudert Gegner in Wände oder Säure | Disrupter (H: "Disturber") | Feld legt Gegner lahm, kein Schaden |
| Force Field | braucht zwei Robos im Stand, Strahl dazwischen; länger = schwächer | Whirlwind | wie Magneton, weiter und schneller |
| Nuke | Selbstmord-Flächenexplosion, 500 | Infector | langsamer Tod, lange Ladezeit, ganz nah |

I: Nuke nimmt der Basis etwa 25 % einer Energiestufe (nicht verifiziert).

### Fahrgestelle [H]

| Firepower | Eigenschaft | Brainpower | Eigenschaft |
|---|---|---|---|
| 2-Legs | langsam, schwach gepanzert | 2-Legs | etwas besser als das Gegenstück |
| Heavy 4-Legs | stärker, watet durch Flachwasser | Spider Legs | langsamer als 2-Legs, gut gepanzert |
| Kangaroo | kurze Sprünge, Anlaufzeit, keine Tunnel | Teleporter | kurze Sprünge, dabei kein Feuer (I: max. 2 Felder, Exe: Sprünge von 2 und 3 Zellen) |
| Caterpillar | sehr stark gepanzert, langsam | Jet-Pack | hüpft über Kleines, nicht über Wasser oder Säure |
| 4-Tires | schnell, leicht gepanzert, billig | Jet-Car | sehr schnell, leicht gepanzert |
| Amphibian | Land und Wasser | Hovercraft | Land, Wasser, Säure |
| Propeller | fliegt, im Flug sehr verletzlich | Antigraviton | überwindet alles, in Bewegung sehr verletzlich |
| Snail | fast unzerstörbar, extrem langsam, 500 | Cube | in Bewegung unverwundbar, kein Feuer, 500 |

M: Die Anzeigewerte im Spiel stimmen nicht (Hovercraft real schneller als Amphibian).

**Zahlenwerte** (Kosten, Reichweite, Nachladezeit, 17 Waffen und 17 Beine) stehen in der Datei `reflux.ini` der Spieldaten [P]. In Web-Quellen gibt es keine vollständige Tabelle. Produktionszeiten: `level1.ini` [P].

### Booster

| Booster | Wirkung [H, I] |
|---|---|
| Speed, Turn Speed | doppelt bzw. dreifach (Exe) |
| Fire Power, Fire Frequency | +30 % |
| Fire Range | +2 Felder (an der Exe bestätigt) |
| Shield | 30 % weniger Schaden |
| Camouflage | unsichtbar bis zum ersten Schuss |
| Maximum Weapon | Power + Range + Frequency in einem |
| Maximum Defense | Speed + Turn Speed + Shield in einem |

- Booster werden einmal gekauft und kosten dann je Robo extra. [H]
- Maximum-Booster setzt die drei Einzelbooster voraus. Camouflage und beide Maximum-Booster schließen sich aus: höchstens zwei der drei. [AP, M]

### Alien-Boni (liegen auf der Karte, einmalig)

- Defense: schluckt 90 % Schaden [H, I]; das Demo-Readme nennt es "unzerstörbar" [R].
- Weapon: waffenspezifische Verstärkung. Speed: deutlich schneller. [H, I]
- Intelligence: vierter Typ im Code, Kachelbits `0x380`, Werte 1 Speed, 2 Defense, 3 Weapon, 4 Intelligence. [AP]

## Wirtschaft und Regeln

- Festes Budget je Mission ("Robo Funds"). Ein zerstörter Robo gibt seine vollen Kosten zurück, dann wird neu gebaut. [H]
- Basis: drei Energiestufen. Treffer füllen die Energie; beim Überlauf explodiert eine Stufe und zerstört alle sichtbaren Gegner. Nach der dritten ist die Basis weg. [H]
- Zwischen den Missionen eigene Dollar-Kasse. Rekorde für Zeit, Basiszustand, Effizienz: eingestellt 1 Mio., verbessert 3 Mio. [H, I]
- Speichern nur zwischen Missionen. [H]
- Verhandeln per Spielautomat: drei Felder mit je 5/10/15 % Auf- oder Abschlag, Sonderfälle gratis, gesperrt oder verdoppelt. [H]

### Preise [M]

Startgeld 2,5 Mio. $. Alle Preise sind an der `rr_soft.exe` bestätigt; welche Waren dort ohne Wirkung sind, steht in `exploration.md`.

| Ware | Preis |
|---|---|
| jeder Einzelbooster | 1 Mio. |
| Maximum Weapon, Maximum Defense | je 10 Mio. |
| Camouflage (ab Mission 15) | 15 Mio. |
| schnellere Produktion, billigere Produktion | 3,5 Mio., 5 Mio. |
| Basisenergie +10 %, dann Regeneration | 4 Mio., 7 Mio. |
| stärkere Explosion, Explosion heilt eigene | 2 Mio., 5,5 Mio. |
| größerer Explosionsradius, dann "nur 99 %" | 4 Mio., 3 Mio. |
| Geheim 1: Robos zielen auf den schwächsten Gegner | 9 Mio. |
| Geheim 2: 10 s unverwundbar nach Produktion | 9 Mio. |
| Geheim 3: volle Energie nach 1 min ohne Beschuss | 4 Mio. |

Shop-Reihenfolge: Basis-Upgrades paarweise, das zweite erst nach dem ersten [AP, I, M]; Geheimerfindungen der Reihe nach [AP]. I meldet, dass "nur 99 %" praktisch nicht wirkt (auch Steam-Meldung: https://steamcommunity.com/app/420970/discussions/0/3826410862738002386/).

## Freigeschaltete Teile je Mission [AP]

Aus der Missionstabelle der `rr_soft.exe` (`0x52F4F0`), hier nicht nachgeprüft. Die Liste ist nicht durchgehend wachsend.

### Firepower

| M | Waffen | Fahrgestelle |
|---|---|---|
| 1 | Chain Gun, Rocket Launcher | 2-Legs |
| 2 | + Homing Missile | 2-Legs |
| 3 | wie 2 | + Caterpillar |
| 4 | + Mine Spreader | 2-Legs, Caterpillar |
| 5-6 | + Magneton | + Heavy 4-Legs |
| 7 | wie 5 | + 4-Tires |
| 8 | + Oiler | wie 7 |
| 9 | wie 8 | 2-Legs, Heavy 4-Legs, Caterpillar (ohne 4-Tires) |
| 10-12 | + Force Field | + 4-Tires, Amphibian |
| 13 | + Nuke (alle 8) | + Kangaroo, Snail |
| 14-16 | alle 8 | alle 8 (+ Propeller) |

### Brainpower

| M | Waffen | Fahrgestelle |
|---|---|---|
| 1 | Laser, Eraser | 2-Legs |
| 2 | Laser, Pulse Gun | 2-Legs |
| 3 | Laser, Pulse, Eraser | 2-Legs, Spider |
| 4 | Laser, Pulse, Buzzer | 2-Legs, Spider |
| 5 | Laser, Pulse, Buzzer, Nitro | 2-Legs, Teleporter, Spider |
| 6 | Laser, Pulse, Buzzer | 2-Legs, Teleporter, Spider, Jet-Car |
| 7 | Laser, Pulse, Buzzer, Nitro, Disrupter | 2-Legs, Teleporter, Spider, Jet-Car |
| 8 | Eraser, Buzzer, Disrupter | Spider, Jet-Car |
| 9-12 | Laser, Pulse, Eraser, Buzzer, Nitro, Disrupter | 2-Legs, Teleporter, Spider |
| 13 | + Infector | 2-Legs, Hovercraft, Antigraviton |
| 14 | wie 13 | 2-Legs, Jet-Pack, Spider, Jet-Car, Hovercraft |
| 15-16 | alle 8 | alle 8 |

## Missionen

Missionsnamen nennt keine Quelle; die Spielreihenfolge steht in `maps/levels.txt` [P]. Die Gegner-KI ist je Mission in der Exe programmiert [P], sie lässt sich also nicht aus den Daten ablesen.

"Geld" = Robo Funds. Rekord = Zeit / Basisfarbe / Effizienz (Höchstprämie). Geld, Rekord und Kauftipp stammen aus M, das Geld von 14 und 15 aus der `rr_soft.exe`.

### Firepower

| M | Ziel und Ablauf | Kniff | Geld | Rekord |
|---|---|---|---|---|
| 1 | Alle Gegner vernichten. Sie warten, bis man nah ist. Verloren bei mehr als 2 Verlusten [I, AP]. | 5-6 Raketenwerfer, außen vorbei [M, I] | 1600 | 3:15 / grün / 100 % (5M) |
| 2 | Basis und Gegner vernichten; Gegner mit Lasern und Pulse Guns (zwei in der Mitte). Die Basis wird kaum verteidigt. | Einer mit Speed durch den Seitengang, Rest verteidigt [M] | 1500 | 9:05 / grün / 40 % (7M) |
| 3 | Basis und Gegner; nur ein Robotyp erlaubt [M, I]. Alien-Boni bei Säulen nahe der Gegnerbasis. | 5 Raketenwerfer, erst Boni holen, von rechts angreifen | 1600 | 12:50 / grün / 17 % (7M) |
| 4 | Konvoi vernichten, den Träger des Prototyps verschonen; er darf nicht ankommen. Türen über grüne Kreisschalter [I]. | Mine Spreader als Kamikaze | 1600 | 6:30 / grün / 30 % (7M) |
| 5 | Karte säubern. Gegner steht an der Küste, greift nicht an, baut nicht [M]. Furten durchs Wasser [I]; Gebläse und Schalter [M]. | Geduld; an Land kämpfen, Elektrowaffen im Wasser stärker | 2400 | 14:29 / grün / 10 % (7M) |
| 6 | Eigene Basis ist verloren; nur ein Robo. Alien-Verteidigung nahe Start, Alien-Waffe in Grube am Rand. | Homing oder Raketen mit Max Weapon, erst Boni, dann jagen | 550 | 5:59 / ohne / 100 % (5M) |
| 7 | Zwei Gegnerbasen; die zweite hinter verschlossenem Tor mit starken Robos. Der Gegner will den Torschalter erreichen. Speed-Boni liegen am Weg. | Schalter blockieren, erste Basis zerstören, Tor als Quetsche nutzen [M] | 1600 | 26:04 / grün / 5 % (7M) |
| 8 | Eigene Basis halten, Angriffe abwehren, alle vernichten. | Ausgänge blockieren (Oiler) [M]; 2 Alien-Waffenboni holen [I] | 1600 | 17:30 / grün / 16 % (7M) |
| 9 | Gegner baut Robos mit Alien-Boni (meist Verteidigung). | Ein Sammler holt Boni, Rest verteidigt | 5000 | 10:18 / grün / 22 % (7M) |
| 10 | Schwebende Festung, endlos Hovercrafts, Öffnungen 2 Felder breit je Seite. Alien-Waffenboni, einer über den linken Weg. | Force Fields durch die Öffnungen bzw. als Riegel vor der Basis | 2400 | 19:59 / grün / 5 % (7M) |
| 11 | Drei Basen, Gegner schicken Cubes. Die Basen werden kaum verteidigt; die Explosion der hinteren trifft die anderen [I]. | Force Fields oder Mine Spreader gegen Cubes, schneller Stoßtrupp | 2400 | 9:35 / gelb / 25 % (9M) |
| 12 | Jagd: Gegner fliehen mit Alien-Speed (Kangaroos), wehren sich kaum. | Treiben, mit Force Field fangen | kein | 19:30 / ohne / 100 % (5M) |
| 13 | Erasers als Gegner [M]. Schienenwagen kreist um die Gegnerbasis; vier Kreisschalter steuern sein Tempo [I]. | Nukes auf schnellen Rädern, Schalterwachen vorher ausschalten | 3900 | 20:05 / grün / 15 % (7M) |
| 14 | Schmale Gänge, viele überlegene Gegner; Gegnerbasis regeneriert [I]. | In einem Zug alle Stufen wegnehmen; Force Fields durch die Basis legen [M] | 3000 | 20:40 / grün / 4 % (7M) |
| 15 | Ständig Gegner mit Alien-Waffen; 7 Waffenboni auf der Karte [I]. Laut [M] muss ein Schalter hinter einer Wand besetzt bleiben; die Exe hat keine solche Regel (siehe exploration.md, Mission 15). | Force Fields paarweise; Explosionen treffen beide Seiten [I] | 3500 | 24:33 / grün / 46 % (7M) |

### Brainpower

| M | Ziel und Ablauf | Kniff | Geld | Rekord |
|---|---|---|---|---|
| 1 | Alle vernichten; Gegner in einem Gehege mit langem Eingang. Alien-Verteidigung links der Basis. Verloren ab 2 Verlusten [I, AP, Exe]. | Gepanzerten Laser als Köder, Erasers am Zaun | 2350 | 3:30 / grün / 100 % (5M) |
| 2 | Angriff: Chain Guns von rechts, Homing aus der Mitte. Gewonnen mit der Basis des Gegners [Exe]. | Pulse Guns, Basis flankieren, Abstand zur Explosion | 3000 | 8:38 / grün / 30 % (7M) |
| 3 | Basis sofort unter Feuer, Brücke, Angreifer auch von hinten; Gegner in Hangars, sechs Wellen [Exe]. Verloren auch mit der eigenen Basis, selbst wenn noch Robos stehen [AP, Exe]. | Fire Range kaufen; Hangars aus der Ferne räumen [M] | 2200 | 9:50 / gelb / 30 % (9M) |
| 4 | Gegnerbasis im abgesperrten Bereich, Schalter in Kartenmitte; Kangaroos kommen links über Rohre. Zwei Alien-Waffenboni. Höchstens sieben Gegner; wer nicht hüpfen kann, wartet hinter dem Tor [Exe]. | Tor zuschlagen lassen, um Gegner zu quetschen [M]; Pulse + Alien-Waffe [I] | 2700 | 24:05 / gelb / 16 % (9M) |
| 5 | Zwei Gegnerbasen, deren Robos zusammengehören und Runden laufen. Wind bläst in drei Gassen in die Säure [Exe]. | Pulse auf Spider [M] bzw. Buzzer mit Speed [I] | 2500 | 31:00 / grün / 17 % (7M) |
| 6 | Wie Firepower 6: Basis nicht zu retten (3 Raketenwerfer, ihre Welle reißt sie mit), Geld für zwei Laser. Züge; Alien-Boni auf den Gleisen. Die übrigen gehen Runden, vier Chain Guns warten, bis der älteste eigene Robo auf (20,10) steht [Exe]. | Speed, Verteidigung, Waffe sammeln, dann alles räumen; Timing für die Züge. Oder zwei Laser mit Reichweitenbooster, die außer Reichweite stehen bleiben (Autopilot) | 550 | 6:05 / ohne / 100 % (5M) |
| 7 | 4 Alien-Waffenboni; Gegner mit Raketenwerfer, Homing Missile und Mine Spreader ohne Obergrenze. Sie sammeln sich, bis drei warten, und nehmen dann zusammen einen von vier Wegen zur Basis [Exe]. | Vier Pulse Guns mit Boni, dann Spawns abschießen. Oder zu fünft mit Jet-Car und Speed an allen vorbei zur Basis (Autopilot) | 3000 | 24:02 / gelb / 14 % (9M) |
| 8 | Tunnelsystem; Gegner sammeln Homing Missiles auf Rädern, zwei greifen an. Alien-Waffenbonus. | Bonus früh holen, Sammelpunkt aus der Deckung stören (I: Eraser) | 2000 | 20:18 / grün / 26 % (7M) |
| 9 | Zug trifft die eigene Basis; grüner Kreis kehrt ihn um, sodass er die Gegnerbasis rammt [I]. | Schalter vor dem zweiten Treffer besetzen [M, I] | 2800 | 15:40 / gelb / 38 % (7M, 9M bei grün) |
| 10 | Stark befestigte Basis, drei Zugänge, Force Fields und Oiler; 1 Feld breite Lücke im Feld an der Rückseite. | Oiler ausschalten, durch die Lücke | 5000 | 26:23 / grün / 23 % (7M) |
| 11 | Burg mit zwei Ringen: Force Fields, patrouillierende Raketenwerfer, Oiler, zwei Türschalter, Rohre. | Erasers durch Wände, Nitro auf Force Field; vor dem Basis-Ende zurückziehen [I]; Geheimerfindungen vorher kaufen [M] | kein | 23:25 / ohne / 54 % (7M) |
| 12 | Ein schwacher Robo, kein Shop. Fallen: Säure, Gebläse, Schienenwagen, mehrere Kreisschalter, Force Fields, Homing-Gruppe. | Gegner in Fallen locken. I vermutet fehlerhafte KI; die Better-Zoom-Mod nennt einen Fix | kein | 16:34 / ohne / 100 % (5M) |
| 13 | Konvoi darf das Ziel nicht erreichen, Land- und Wasserweg; Alien-Speed auf der Karte. | Nitro friert Wasser ein, beim Tauen ertrinken Gegner [I]; Disrupter auf Hovercraft [M] | 2500 | 3:56 / grün / 66 % (7M) |
| 14 | Eigene starke Armee ist eingesperrt; Schalter im roten Quadrat öffnet. | Mit Jet-Pack zum Schalter springen [M, I] | 1550 | 9:08 / ohne / 100 % (5M) |
| 15 | Gegner mit vielen Alien-Boni. | Camouflage mit Infector [M] oder Cubes mit Pulse Gun [I]; Boni links | 4200 | 40:50 / grün / 20 % (7M) |

### Alien-Mission (16) [M, AP]

- Ein Konvoi Aliens läuft zur Superwaffe. Den zweiten bremsen, den führenden auf dem großen Schalter am Kartenende einfrieren.
- Sobald ein Alien den gesperrten Bereich öffnet, hinein: 5 Robos halten den großen Schalter im Raum, der 6. geht durch die letzte Tür.
- M nennt 6 Nitrogrenade auf Jet-Car. Ob beide Kampagnen dieselbe Karte nutzen, ist offen (M führt eine Alien-Mission, AP zählt Mission 16 je Seite).

## Karten, Gelände

- Raster 128 x 128 Kacheln, 200 Welteinheiten je Kachel (Laufzeit). [AP]
- Wasser (nur solange die Waffe herausragt), Säure, Gebläse, Tore an Bodenschaltern (aktiv nur, solange ein Robo darauf steht; schließendes Tor zerquetscht), Schienenfahrzeuge. [H]
- 44 Karten; Format siehe `docs/exploration.md`. [P]

## Mehrspieler

- Bis 4 Spieler, TCP/IP (LAN oder Internet), reines Deathmatch. [H, S]
- Einstellbar: Karte, Geld, Teilesatz, Alien-Boni (aus, einmal, Nachschub, dauerhaft), Name, Seite; Chat mit C. [H]
- Takt richtet sich nach dem langsamsten Rechner. [H]
- Nutzer melden hängendes "Wait for resynchronization": https://steamcommunity.com/app/420970/discussions/0/217691032430277996/

## Technik, Fassungen

- Renderer: Software (`rr_soft.exe`, MMX mit farbigem Licht), Direct3D 5 (`rr_dx5.exe`), Glide (`rr_glide.exe`), Starter `RRUMBLE.EXE`. [R, AP]
- Windows 95, Pentium 133, 16 MB; Indeo-5-Videos; DirectX 5. [H]
- Erschienen Februar 1998 (Polen: "Reflux"). GOG: "1.08 hotfix" mit nGlide und OGG-Musik; Hotfix 11/2019 gegen Hänger nach dem 3dfx-Logo. [G, AP]
- Simulation läuft im 32-ms-Takt; unter Glide fragt das Spiel jedes zweite Bildwechselsignal an (30 fps). [AP]
- PAK-Format "VFSD": siehe `docs/exploration.md`; Archive haben Vorrang vor losen Dateien. [AP, P]

## Steuerung [H, R]

Esc Menü, F1 Hilfe, Leertaste Baubildschirm, Enter oder Doppelklick Befehl, Shift+1-6 Gruppen, Entf/Bild ab drehen, Einfg/Bild auf zoomen, Pos1/Ende neigen, Strg+F1-F4 Kamera auf Basis 1-4, P Pause, D Screenshot, F Filter, M Mipmaps, S Schatten, C Chat. Cheat: Shift+W+N gewinnt die Mission, Shift+L+S verliert sie. [AP]

## Offen

- Zahlenwerte der Teile aus `reflux.ini` auslesen (Spieldaten, nicht aus dem Web).
- Missionsnamen, genaue Gegneraufstellung mit Koordinaten (`.ir`, `.map`, KI in der Exe).
- Widerspruch Fire Range (+2 Felder oder +30 %).
- Netzwerkprotokoll, Spielstandformat.

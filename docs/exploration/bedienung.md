# Befehlen, Karte, Meldungen, Basen und Tasten

Part of [exploration.md](../exploration.md).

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

**Hinweiszeile** unten („TIP“ blinkt im Sekundentakt): ab dem Start 600 (Bauen mit Space), im ersten Baubildschirm 602, im zweiten 605, nach dem ersten Schließen 604 (Rechtsklick auf die Karte). 600 und 604 gehen mit der nächsten Maustaste (600 am Orakel mit der rechten Taste belegt, `scenarios/terraflux1.txt`; mit der linken **angenommen**).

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

**Feuerball beim Treffer** (ROB-5991, aus der Exe gelesen und am Orakel verglichen; umgesetzt in `World::hit_base` und `Mission::advance_effects`). Die Schadensfunktion `0x41e23c` lässt selbst bei jedem Treffer im Umkreis denselben Feuerball platzen wie ein Treffer am Robo (`0x41e34d` ruft `0x45fe30`: Explosion Typ 7, Größe 60, 70 über der übergebenen Stelle, siehe „Höhe der Feuerbälle“ (`kampf.md`)), noch bevor die Energie sinkt. `Shot::tick` (`0x488f7c`) braucht darum keinen eigenen Aufruf. Die Stelle ist der Ort des Geschosses samt seiner Höhe (Rakete, Laser, zielsuchende Rakete, Puls, Eraser), bei Maschinengewehr, Magnet, Buzzer, Druckwellen, Störringen, Atombombe und ablaufender Mine die Basis oder das Ziel am Boden. Nur das Legen einer Mine platzt nicht. Das Kraftfeld schaltet den Feuerball ab (`0xa7dc8c`, `0x4a315c`) und würfelt stattdessen zehnmal mit 1 zu 30 einen bis 100 neben die Basis. Am Orakel (Mission 2, Basis des Rechners per `poke` vor die eigene geholt, `a7ddc0`/`a7ddc4`) an Laserbolzen und an den Raketen des Raketenwerfers gesehen. Ohne Geschoss steht der Ball 70 über dem Boden der Basis.

**Nicht nachgebaut:** die Ausnahmen der Druckwelle durch Forschung und in Mission 6, der halbe Radius und Schaden in Mission B8 (die Missionsvariable 7 zählt ab 0; B6 hat beides). Der Rechnergegner greift bisher nur in den Missionen 2 und 3 Basen an.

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

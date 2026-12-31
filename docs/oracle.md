# Orakel: das Original unbeaufsichtigt laufen lassen

`rr_soft.exe` (GOG 1.08) läuft unsichtbar und stumm auf dem eigenen Rechner und schreibt Bilder aus dem Spiel. Damit wird jeder Schritt der Engine gegen das Original geprüft. Kein Bildschirmfoto, keine Änderung an den Spieldateien.

## Aufruf

```sh
uv run --no-project python -I tools/build.py
uv run --no-project python -I tools/oracle.py --scenario tools/oracle/scenarios/start.txt
uv run --no-project python -I tools/oracle_compare.py <Lauf A> <Lauf B>
uv run --no-project python -I tools/test_oracle_guard.py
```

Spieldaten: `.local/game-gog/DATA/` (`rr_soft.exe`, `rrpak.lst`, `PAK/`), aus dem GOG-Setup mit innoextract entpackt. Das Skript legt davon eine Kopie unter `.local/oracle/game/` an. Jeder Lauf bekommt einen eigenen Ordner `.local/oracle/runs/<Name>-<Zeit>/` mit Bildern, `game.log` und `runner.log`.

| Schalter | Wirkung |
|---|---|
| `--seconds` | Zeitlimit, danach wird das Spiel beendet (Vorgabe 120) |
| `--fps` | höchstens so viele Bilder je Sekunde Echtzeit (Vorgabe 60), 200 beschleunigt |
| `--rate` | Bilder je Sekunde Spielzeit (Vorgabe 60) |
| `--real-clock` | echte Uhr statt virtueller |

## Aufbau

| Teil | Aufgabe |
|---|---|
| `tools/oracle/runner.cpp` | startet das Spiel auf eigenem Desktop in einem Windows-Job (1 GB, ein Prozess, Zeitlimit) und überwacht den sichtbaren Desktop |
| `tools/oracle/ddraw.cpp` | Ersatz-`DDRAW.dll` neben der Exe: DirectDraw im Arbeitsspeicher, Bilder, Eingaben, Uhr, Stummschaltung |
| `tools/oracle/rrumble.ini` | Einstellungen des Originals: Software-Renderer, Ton und CD aus |
| `tools/oracle/scenarios/` | Szenarien als Textdatei |
| `tools/oracle/masks.txt` | ausgenommene Stellen je Bild |

Die DLL hängt sich in die Importtabelle der Exe: DirectDraw, Uhr (`GetTickCount`, `timeGetTime`, `Sleep`, `GetLocalTime`), Maus und Tastatur, `PeekMessageA`, Fenster, Dialoge, `WinExec`, Ton (DirectSound, MCI, Mixer) und Video. Fehlt ein erwarteter Import, bricht der Lauf mit Code 5 ab.

## Wächter

Alle 50 ms prüft der Runner, und bei einem Verstoß beendet er das Spiel (Exit-Code 1):

- kein Fenster des Spiels auf dem sichtbaren Desktop, nie im Vordergrund;
- Bildschirmauflösung unverändert;
- weder das System-DirectDraw noch ein Ton-Modul geladen, keine Audiositzung.

`tools/test_oracle_guard.py` beweist, dass er anschlägt: `oracle_probe.exe` erzeugt ein (nie sichtbares) Fenster auf dem sichtbaren Desktop beziehungsweise lädt den Tontreiber ohne etwas abzuspielen.

Exit-Codes: 0 Szenario zu Ende, 1 Verstoß, 2 Aufbau, 3 Zeitlimit, sonst Code des Spiels.

## Szenarien

Eine Anweisung je Zeile, `#` leitet einen Kommentar ein.

| Anweisung | Wirkung |
|---|---|
| `frames n` | n Bilder laufen lassen |
| `move x y` | Maus setzen |
| `click x y`, `rclick x y` | hinfahren und klicken |
| `key vk` | Taste (Windows-VK-Code, dezimal) |
| `keydown vk`, `keyup vk` | Taste gedrückt halten und loslassen (mit `frames` dazwischen) |
| `ldown`, `lup` | linke Taste gedrückt halten und loslassen (Aufziehrahmen) |
| `shot name` | aktuelles Bild als `name.png` |
| `trace` | ab jetzt jeden Robo in `game.log` schreiben, sobald er sich ändert: Ort, Blickrichtung (0 bis 255), nächster Wegpunkt, ausgewählt, Animationsbild der Beine, Höhe (z, nach unten), Zähler der Würfel-Verwandlung, Trefferpunkte; dazu jede fliegende Rakete je Bild: Ort (z nach oben), Tempo, Feuerkraft, Schütze |
| `peek adresse n` | n Wörter des Spielspeichers ab der Adresse (hex) in `game.log` schreiben, als hex und als Float; `a*b` folgt dem Zeiger bei a und addiert b (`ac3c00*30*70`) |
| `poke adresse wert` | ein Wort (dezimal) an die Adresse (wie bei `peek`) schreiben, für Proben, die keine Mission hergibt, etwa mehr Geld (`scenarios/limit.txt`) |
| `copy von nach` | ein Wort von einer Adresse an eine andere kopieren (beide wie bei `peek`), etwa einen Zeiger (`scenarios/cube.txt`) |
| `tris` | jedes Dreieck des nächsten Bildes mit Ecken, Texturkoordinaten, Tiefe (`z` = 12 / Abstand) und Farbe in `game.log` schreiben (hängt sich dazu im Speicher in `rr_soft.exe` 0x4c1060 ein) |
| `quit` | Spiel beenden |

Die Schritte laufen im Faden des Spiels, gezählt in Bildern. Wartet das Spiel ohne neues Bild (etwa bis eine Taste losgelassen wird), zählen je 20000 Abfragen als ein Bild. So hängt kein Szenario an der Geschwindigkeit des Rechners.

`scenarios/end-won.txt` und `end-lost.txt` gewinnen und verlieren die erste Mission mit den Cheats und halten Meldung, Türen, Speichern und Bericht fest; verglichen wird mit `.local/bin/end-shots/` aus `tests/test_game.cpp`.

`scenarios/caterpillar.txt` baut in A1 einen Caterpillar (Beine 3 statt 0) und schreibt stehend und laufend je Bild die Texturen aller Dreiecke, zusammen mit Bildzähler und Schrittmerker.

`scenarios/sprites.txt` misst in A1 die Größe der Sprites im Kampf (Ergebnis in `exploration.md`, Abschnitt „Sprites“): aus den Dreiecken folgt die Größe als halbe Kante in Pixeln * (12 / z) / 1000 (`-Seconds 420 -Fps 200`).

`scenarios/mission2.txt` führt aus einer neuen Kampagne in Mission 2 (Mission 1 per Cheat gewonnen, ohne zu speichern, Bericht, Auftrag, Start) und hält Start, Bauschirm mit der zielsuchenden Rakete, den gebauten Robo und die beiden Wachen des Rechners fest; verglichen wird mit dem Testfall `mission_a2_runs_as_the_original`.

`scenarios/mission3.txt` gewinnt die Missionen 1 und 2 per Cheat und hält in Mission 3 den Start, die Weapon-Boni, die Defense-Boni des Rechners und später dessen Wachen darauf fest; verglichen wird mit den Testfällen `mission_3_draws_*`. Der Lauf dauert länger als die Vorgabe von 120 Sekunden: mit `-Seconds 480` starten.

`scenarios/dust.txt` ist `cube.txt` bis zur ersten Rolle und hält um deren Ende Bilder und Dreiecke des Staubs fest (`exploration.md`, Abschnitt „Staub beim Landen“). Für das Känguru `copy a87660 a87658` statt des Würfels, dann den Robo bei (155, 165) wählen und nach (500, 250) schicken.

`scenarios/spots.txt` hält die Scheinwerfer der Missionen 4 und 8 fest, jedes Bild mit dem Bildzähler (`peek 535b30 1`), denn Lauf und Puls hängen an ihm. Verglichen wird mit dem Testfall `spotlights_light_the_floor`. Mit `-Seconds 900` starten.

`scenarios/ribbon.txt` baut in Mission 2 drei Robos mit der zielsuchenden Rakete, schickt sie zu den Wachen und hält 60 Bilder samt Dreiecken fest, für das Band hinter der Rakete (`exploration.md`, Abschnitt „Band“; `-Seconds 540 -Fps 200`).

`scenarios/eraser.txt` baut in A1 drei Robos, deren MG mit `copy` durch den Eraser ersetzt ist, führt sie in die Basis des Rechners und hält Bilder, Dreiecke und die Bandorte aus dem Speicher fest (`exploration.md`, „Band und Geschoss des Erasers“; `-Seconds 500 -Fps 200`).

`scenarios/beam.txt` und `infector.txt` bauen in A1 Robos mit dem Laser (mit Waffenbonus) oder dem Infector (beide per `copy`) und halten ein Bild des Kampfs mit Dreiecken und Objektliste fest: die stehenden Strahlen mit Rauch beziehungsweise Kugeln, Schein und Spur (`exploration.md`, „Dauerstrahl“ und Mission 15; `-Seconds 600 -Fps 200`).

`scenarios/bonus.txt` baut in A1 drei Robos mit MG, gibt dem neuesten mit `poke` die Alien-Boni (Liste der Robos ab `0xc234d0`, Defense `+0x484`, Speed `+0x488`, Weapon `+0x48a`) und hält ihn stehend (mit `trace` und Bildzähler), laufend mit Nachbildern und im Kampf mit dem großen Mündungsfeuer fest (`-Seconds 420 -Fps 200`).

`scenarios/mission4.txt` gewinnt die Missionen 1 bis 3 per Cheat und hält in Mission 4 den Start und eine zweite Kameraposition mit den Toren fest (Testfall `mission_4_draws_its_gates`, `-Seconds 540`).

`scenarios/mission5.txt` gewinnt die Missionen 1 bis 4 per Cheat und hält in Mission 5 den Start und ein Gebläse fest, gewinnt sie per Cheat und hält in Mission 6 den Start und die Gegner an der eigenen Basis fest (Testfall `missions_5_and_6_draw_their_views`, `-Seconds 560`).

`scenarios/mission7.txt` gewinnt die Missionen 1 bis 6 per Cheat und hält in Mission 7 den Start und das Tor fest, gewinnt sie per Cheat und hält in Mission 8 den Start und eine Gruppe des Rechners fest (Testfall `missions_7_and_8_draw_their_views`, `-Seconds 540 -Fps 200`).

`scenarios/mission9.txt` gewinnt die Missionen 1 bis 8 per Cheat und hält in den Missionen 9 und 10 den Start und später die Basis des Rechners fest, in Mission 10 dazu zwei Kraftfelder mit ihrem Strahl (Testfälle `missions_9_and_10_draw_their_views` und `mission_10_draws_a_force_field_and_what_floats`, `-Seconds 900 -Fps 200`).

`scenarios/switch.txt` gewinnt die Missionen 1 bis 3 per Cheat, schickt in Mission 4 einen Robo über einen Bodenschalter auf den nächsten und wieder weg und hält das grüne Leuchten fest, auch mit per `poke` gedeckelter Obergrenze (`-Seconds 560 -Fps 200`).

`scenarios/magneton.txt` und `buzzer.txt` bauen in A1 Robos mit dem Magneton- oder Buzzer-Kopf (`copy` auf die Tabelle der Köpfe bei `0xa876ac`). Das erste schreibt mit `trace` Höhe und Richtung der geworfenen Robos, das zweite verlängert per `poke` die Reichweite (Float bei `0x80` des Kopftyps) und hält das Band in Bildern und Dreiecken fest (`-Seconds 450 -Fps 200`).

`scenarios/messages.txt` löst in A1 jede Statusmeldung aus, indem es in den Speicher des Spiels schreibt (Ergebnis in `exploration.md`, Abschnitt „Statusmeldungen“).

`scenarios/markers.txt` baut in A1 sechs Robos, minen einen (`poke` auf `robot+0x4a4`), steckt einen an (`+0x4ac`) und sprengt einen dritten (Trefferpunkte auf 3, Magnet an); `tris` je Bild zeigt Minenanzeige, Magnetfunken und die Rauchspuren der Explosionsteile (ROB-6090, `-Seconds 420 -Fps 200`).

`scenarios/split.txt` baut in A1 drei Raketenwerfer, gibt ihnen per `poke` den Waffenbonus und protokolliert mit `trace` jede Rakete mit Kurs, Seite und Spaltzähler (ROB-6011).

`scenarios/alien.txt` baut in A1 drei Robos mit dem Alien-Kopf (`copy` auf die Tabelle der Köpfe) und schreibt mit `trace` jede Alien-Rakete mit Alter und Drehung (Zeilen `alien`) samt den kleinen, die sie abwirft (ROB-6300, `-Seconds 600 -Fps 200`). Für Schein und Rauch vor einem `shot` der Flugzeit `tris` einfügen.

`scenarios/build.txt` hält den Baubildschirm fest (mehrere Bilder nach dem Öffnen, Wahl eines Teils, Bestellen, ohne Geld) und die Fertigung in der Missionsansicht. Der Testfall `mission_a1_builds_a_robot` rendert die passenden Zustände nach `.local/bin/mission-shots/build-*.png`.

## Gleichheit zweier Läufe

Gemessen mit `scenarios/start.txt`: sieben Bilder, sechs davon bis zum Start von Mission A1 und der Baubildschirm. Zwei Läufe sind pixelgleich bis auf das blinkende „TIP" unten links (0,06 % eines Bildes, in `masks.txt` ausgenommen).

Die virtuelle Uhr ist nicht vollständig gleich: Die Spielzeit zweier Läufe wich um bis zu 0,5 s ab. Die Ursache ist nicht geklärt. Animationen, die an der Uhr hängen, brauchen deshalb eine Maske.

## Messungen

**Eingabeschleife (belegt):** Sie läuft auf dem versteckten Desktop. Das Original nimmt Maus und Tasten an, das Szenario führt bis in Mission A1.

**Takt (belegt für zwei Vorgänge):** Gemessen mit `-Rate 60` und `-Rate 30`, also halb so vielen Bildern je Sekunde Spielzeit.

| Vorgang | Verhalten |
|---|---|
| Fertigung eines Robos MG + 2-Bein A | hängt an der Zeit: in beiden Läufen rund 6,5 bis 7 s Spielzeit, bei `-Rate 30` nach halb so vielen Bildern |
| Strudel der Basis | hängt am Bild: bei gleicher Bildnummer in beiden Läufen gleich |

Die frühere Vermutung, die ganze Spiellogik hänge an der Bildrate, stimmt so nicht.

**Befehlsweg (belegt an Exe und Orakel):** Ein Linksklick auf den eigenen Robo wählt ihn aus, nach dem Bauen ist keiner ausgewählt. Ein Linksklick auf den Boden oder auf die kleine Karte schickt ihn hin. Rechtsklick hebt die Auswahl auf, Enter dreht nur die Kamera gerade. Den Doppelklick aus dem Handbuch hat niemand gebraucht und niemand geprüft.

**Laufen (belegt, `scenarios/walk.txt`):** der erste Robo von A1 (MG auf 2-Bein) von Zelle (35,2) aus, zwei Befehle nacheinander.

| Befehl | Ziel | Takte Original | Takte Engine | Ende (x, y, Richtung) |
|---|---|---|---|---|
| Klick auf den Boden | (38,6) | 270 | 270 | 7694,803 / 1296,402 / 32 |
| Klick auf die kleine Karte | (20,21) | 1205 | 1205 | 4099,114 / 4296,088 / 64 |

Die Takte des Originals sind die Bilder vom Befehl bis zur Ankunft mal 5/8. Alle mitgeschriebenen Orte und Richtungen (262 und 1171 Bilder) kommen in derselben Reihenfolge in der Engine vor. Rechnet das Original zwei Takte in einem Bild, fehlt der erste im Protokoll (8 und 34 Mal).

**Fertiger Robo (belegt):** Er steht sofort zwei Zellen neben der Basis, Richtung 0, im gemessenen Lauf auf (35,2). Die Zelle zieht die Zufallszahl der Spiellogik, die auch andere Stellen verbrauchen. Darum war sie bei `-Rate 30` eine andere als bei `-Rate 60`, und die Engine zieht in diesem Lauf eine andere Zelle.

**Roboter im Bild (`scenarios/robots.txt`):** baut den ersten Robo, schickt ihn zweimal los und springt mit Rechtsklick auf die kleine Karte zu den Gegnern (Kamera danach bei 2900, 6052). Die Bilder vergleicht `exploration.md`, Abschnitt „Roboter im Bild“.

**Auswählen und befehlen (`scenarios/select.txt`):** baut den ersten Robo, wählt ihn aus, schickt ihn los, zieht einen kurzen und einen langen Rahmen, speichert Gruppe 1 und ruft sie auf. Drücken und Loslassen sind dort getrennt (`ldown`, `lup`). Die Bilder vergleicht `exploration.md`, Abschnitt „Auswählen und befehlen“.

**Warten auf die Höhe (`scenarios/jetwalk.txt`):** ein Robo mit Düsenrucksack läuft in A1 los, zweimal wird seine Höhe (`+0x454`) im Lauf auf 0 gesetzt. Er steht, bis er wieder bei 95 ist (ROB-6039, `exploration.md`, Abschnitt „Laufen“). Die Höhenkarte zum Vergleich mit der Engine liegt bei `0x53df80` (ein Float je Viertelzelle, oben negativ, 512 je Zeile), die Flags der Zellen bei `0x89df8c` (16 Bytes je Zelle, `0x800` je Zeile).

**Flamme (`scenarios/jetpack.txt`):** wie beim Würfel, mit dem Düsenrucksack: erst das Aufsteigen, dann einmal rund um den Robo. Die Flamme sind die verodert gezeichneten Dreiecke (Flags `0x20100`) mit vier wechselnden Texturen; `tris` gehört zum Bild nach dem folgenden `shot`. Ergebnis in `exploration.md`, Abschnitt „Laufen“.

**Würfel (`scenarios/cube.txt`):** A1 baut kein Würfel-Chassis, das Szenario biegt vorher mit `copy` den Beintyp 0 auf den des Würfels um. Die Spalte `morph` von `trace` ist der Zähler der Verwandlung. Ergebnis in `exploration.md`, Abschnitt „Würfel-Chassis“.

**Absturz (beobachtet, Ursache unbekannt):** Ein Lauf mit einem anderen zweiten Ziel endete beide Male um Bild 7100 mit `0xC0000005`, mit und ohne `trace`. `scenarios/walk.txt` läuft durch.

**Kampf (`scenarios/fight.txt`):** baut je drei Robos mit MG und Raketenwerfer, wählt alle mit einem Rahmen, schickt sie über die kleine Karte zu den Gegnern und nimmt alle 20 Bilder ein Bild auf (`f001` bis `f200`). Die Bilder vergleicht `exploration.md`, Abschnitt „Kämpfen im Bild“.

**Terraflux 1 (`scenarios/terraflux1.txt`):** Start, Gehege und was der Rechner tut, wenn erst ein Laser und dann ein Eraser davor steht. Ergebnis in [terraflux.md](terraflux.md), „Mission 1“. Ein Rahmen wählt nur aus, wenn zwischen `ldown`, `move` und `lup` ein paar Bilder liegen (`sel` in `trace`).

**Terraflux 2 (`scenarios/terraflux2.txt`):** gewinnt Terraflux 1 mit dem Cheat, geht ohne Speichern in Mission 2 und nimmt den Start und viermal die linke Gasse auf, `trace` schreibt dazu jeden Robo. Ergebnis in [terraflux.md](terraflux.md), „Mission 2“. Der Bildzähler `0x535b30` läuft von Mission zu Mission weiter, das Szenario setzt ihn deshalb beim Start auf den Stand einer ersten Mission.

**Terraflux 3 (`scenarios/terraflux3.txt`):** gewinnt Terraflux 1 und 2 mit dem Cheat und nimmt den Start und die erste Welle auf der Nordbrücke auf. Danach zählen fünf ihrer sechs Robos per `poke` als nicht geschickt, so geht die zweite Welle los, und zum Schluss verschwindet die eigene Basis, obwohl ein Robo steht: verloren. Mit `--seconds 700 --fps 600` starten. Ergebnis in [terraflux.md](terraflux.md), „Mission 3“.

**Terraflux 4 (`scenarios/terraflux4.txt`):** gewinnt Terraflux 1 bis 3 mit dem Cheat und setzt vor dem Start die Zufallszahl der Spiellogik (`0x537a4c`) auf 0, womit auch die Engine anfängt: So bauen beide denselben ersten Robo. Aufgenommen werden der Start, der Hof hinter dem Tor und was geschieht, wenn ein Laser auf dem Schalter steht. Zum Schluss verschwindet die eigene Basis. Mit `--seconds 900 --fps 600` starten, das dauert etwa sechs Minuten. Ergebnis in [terraflux.md](terraflux.md), „Mission 4“.

**Terraflux 5 (`scenarios/terraflux5.txt`):** gewinnt Terraflux 1 bis 4 mit dem Cheat und setzt die Zufallszahl wie bei Terraflux 4. Aufgenommen werden der Start, die zweite Basis und ein Laser, den der Wind in die Säure bläst, danach laufen die Robos noch 4000 Bilder ihre Runden. Mit `--seconds 1500 --fps 600` starten, das dauert etwa acht Minuten. Ergebnis in [terraflux.md](terraflux.md), „Mission 5“.

**Terraflux 6 (`scenarios/terraflux6.txt`):** gewinnt Terraflux 1 bis 5 mit dem Cheat und setzt die Zufallszahl wie bei Terraflux 4. Aufgenommen werden der Start und der Hinterhalt. Danach setzt `poke` den eigenen Laser auf dessen Auslöser (20, 10), und `trace` schreibt mit, wer auf ihn losgeht und wie die übrigen ihre Runden laufen. Steht ein neuerer Robo vorn in der Liste, ist der vorige `c234d0*8`. Mit `--seconds 1800 --fps 600` starten, das dauert etwa zwölf Minuten. Ergebnis in [terraflux.md](terraflux.md), „Mission 6“.

**Terraflux 7 (`scenarios/terraflux7.txt`):** gewinnt Terraflux 1 bis 6 mit dem Cheat und setzt die Zufallszahl wie bei Terraflux 4. Aufgenommen werden der Start, der Sammelplatz des Rechners bei Bild 7343 und ein späterer Moment, `trace` schreibt alle Robos mit. Niemand spielt. Mit `--seconds 900 --fps 2000` starten, das dauert etwa fünf Minuten. Ergebnis in [terraflux.md](terraflux.md), „Mission 7“.

**Offen:** Die Regeln des Schießens und die Gegner-KI sind nicht gemessen, nur ihr Bild.

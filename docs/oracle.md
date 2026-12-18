# Orakel: das Original unbeaufsichtigt laufen lassen

`rr_soft.exe` (GOG 1.08) läuft unsichtbar und stumm auf dem eigenen Rechner und schreibt Bilder aus dem Spiel. Damit wird jeder Schritt der Engine gegen das Original geprüft. Kein Bildschirmfoto, keine Änderung an den Spieldateien.

## Aufruf

```sh
pwsh -File tools/build.ps1
pwsh -File tools/oracle.ps1 -Scenario tools/oracle/scenarios/start.txt
uv run --no-project python -I tools/oracle_compare.py <Lauf A> <Lauf B>
uv run --no-project python -I tools/test_oracle_guard.py
```

Spieldaten: `.local/game-gog/DATA/` (`rr_soft.exe`, `rrpak.lst`, `PAK/`), aus dem GOG-Setup mit innoextract entpackt. Das Skript legt davon eine Kopie unter `.local/oracle/game/` an. Jeder Lauf bekommt einen eigenen Ordner `.local/oracle/runs/<Name>-<Zeit>/` mit Bildern, `game.log` und `runner.log`.

| Schalter | Wirkung |
|---|---|
| `-Seconds` | Zeitlimit, danach wird das Spiel beendet (Vorgabe 120) |
| `-Fps` | höchstens so viele Bilder je Sekunde Echtzeit (Vorgabe 60), 200 beschleunigt |
| `-Rate` | Bilder je Sekunde Spielzeit (Vorgabe 60) |
| `-RealClock` | echte Uhr statt virtueller |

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
| `shot name` | aktuelles Bild als `name.png` |
| `quit` | Spiel beenden |

Die Schritte laufen im Faden des Spiels, gezählt in Bildern. Wartet das Spiel ohne neues Bild (etwa bis eine Taste losgelassen wird), zählen je 20000 Abfragen als ein Bild. So hängt kein Szenario an der Geschwindigkeit des Rechners.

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

**Offen:** Laufen, Schießen und Gegner-KI sind nicht gemessen. Einzelklick und Enter auf ein Ziel haben den ausgewählten Robo in den Versuchen nicht bewegt, der Befehlsweg ist noch zu klären (Schritt 6).

**Beobachtet:** Wo der fertige Robo steht, war in zwei Läufen mit `-Rate 60` gleich und mit `-Rate 30` anders. Vermutet: eine Zufallszahl, die an der Uhr hängt.

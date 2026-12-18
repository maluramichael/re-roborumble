# Plan

## Weg

Eigene Engine, die die Original-Daten liest, wie bei re-gruntz. Kein Code aus der Exe, keine Hooks in der Engine. Die Exe (1,2 MB Code, Missions-KI fest einprogrammiert) wird nur gelesen: je Verhalten die Stelle suchen, verstehen, neu schreiben.

## Entscheidungen

| Thema | Entscheidung | Warum |
|---|---|---|
| Sprache, Ziel | C++17, CMake, Win32, `v141_xp` | Playbook Abschnitt 1: alle Spiele laufen ab XP |
| Gemeinsamer Code | anvil, fester Tag | Abschnitt 27 |
| Renderer | Schnittstelle mit Direct3D 9 und Software-Rasterer, GDI als Rückfall | Abschnitt 3, das Spiel ist echtes 3D |
| Daten | PAK direkt lesen, keine Umwandlung; CD und GOG | Daten sind gleich (`docs/exploration.md`) |
| Orakel | `rr_soft.exe` (GOG) nativ auf verstecktem Desktop, Bilder aus dem Prozess | Abschnitt 24 Weg 2; der Software-Renderer braucht keine Grafikkarte |
| Filme | eigener Indeo-5-Decoder, ffmpeg nur als Prüfmaßstab | Abschnitt 25, Windows 10 und 11 liefern den Codec nicht mit |
| Reihenfolge | Slice in Spielreihenfolge, erst Red Star, dann Terraflux | Abschnitt 23 |

## Meilenstein 1: vom Start bis zum Ende der ersten Mission (Red Star 1)

Fertig heißt: Start ohne Argumente, Hauptmenü, neue Kampagne, Briefing, Mission A1 mit Roboterbau, Kampf, Sieg oder Niederlage, Abschlussbericht. Ein Autopilot spielt das mit echten Eingaben durch, die Bilder halten den Vergleich mit dem Original.

| Schritt | Inhalt | Prüfkriterium |
|---|---|---|
| 1 Gerüst | `engine/`, `app/`, `tests/`, PAK-Leser, Fenster mit beiden Renderern, Hintergrundmodus, Hooks, Icon, `progress/features.txt`, README, LICENSE | Test liest alle 2108 Einträge; `-shot` liefert mit beiden Renderern das gleiche Bild |
| 2 Orakel | Original unsichtbar und stumm starten, Bilder aus dem Spiel, Szenario als Textdatei | zwei Läufe mit gleichem Szenario liefern gleiche Standbilder |
| 3 Hauptmenü | `.dlg`-Ablauf, Schriften, Texte, Menüfigur Zuom IV, Töne, Spiel verlassen | Menübild gegen Orakel |
| 4 Missionsstart | Seitenwahl, Vertreterin, Briefing mit Kameraflug (`.seq`), Missionsvorschau | Prüfpunkte gegen Orakel |
| 5 Karte sehen | Boden, Hindernisse, Modelle mit Animation, Licht und Schatten, Kamera, Zoom | A1 an festen Kamerapunkten gegen Orakel |
| 6 Roboter | Basis, Roboterbau, Kosten, Auswahl, Befehle, Wegfindung | Test baut und bewegt Robos kopflos; Bauzeit und Wege wie im Original |
| 7 Kampf | Waffen aus A1, Gegner, Booster, Sieg und Niederlage, Bericht, Speichern | Autopilot gewinnt A1 ohne Eingriffe |
| 8 Vorspann | Logos und Videos (Indeo 5), Untertitel, `intro.scr`; Einstellung "Filme überspringen", Standard an | Bilder und Ton gegen ffmpeg |

Schritt 8 steht im Spiel vorn, wird aber zuletzt gebaut: Filme sind standardmäßig übersprungen und halten sonst niemanden auf.

### Karten

Epic #5277. Angelegt und nacheinander gesperrt: #5278 (Schritt 1), #5279 (Schritt 2), #5280 (Schritt 3).

**Noch ohne Karte: Schritte 4 bis 8 und die Zerlegung von Meilenstein 2.** Die Sitzung von #5280 legt sie vor ihrem Abschluss als Kinder von #5277 an, jedes durch das vorige gesperrt, mit Warum, Was gebaut wird, Prüfkriterien und Grenzen aus der Tabelle oben und aus `docs/exploration.md`. Lässt das Board nicht alle zu, nennt die letzte angelegte Karte den Rest, und deren Sitzung legt ihn an.

## Nach Meilenstein 1

1. Red Star 2 bis 16: je Mission Regeln und KI aus der Exe, neue Waffen und Beine, Autopilot bis dorthin.
2. Einkauf zwischen den Missionen (Spion, Professor, Booster, Erfindungen, Spielautomat).
3. Terraflux 1 bis 16, Alien-Finale, Abspann.
4. Mehrspieler (`dm1` bis `dm9`), Editor.
5. Moderne Steuerung, freie Auflösung, Launcher, Setup, CI, Release.

## Offen

- `.bf` Bytes 2 bis 8, `.lgd`, `.flp`, `.shd`, `.fnt`: klären, wenn der Schritt sie braucht (spätestens Schritt 5).
- Spiegelung der y-Achse und Maße einer Zelle: mit dem Orakel.
- Läuft die Eingabeschleife des Originals auf einem versteckten Desktop? Klärt Schritt 2.
- Takt der Spiellogik: **vermutet** an die Bildrate gekoppelt (laut RoboRumbleAP läuft die Glide-Fassung bei halbiertem Bildtakt langsamer). In Schritt 2 messen.

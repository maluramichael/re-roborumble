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
| 2 Orakel | Original unsichtbar und stumm starten, Bilder aus dem Spiel, Szenario als Textdatei | zwei Läufe mit gleichem Szenario liefern gleiche Standbilder (`oracle.md`, `slice.md`) |
| 3 Hauptmenü | `.dlg`-Ablauf, Schriften, Texte, Menüfigur Zuom IV, Töne, Spiel verlassen | Menübild gegen Orakel |
| 4 Missionsstart | Seitenwahl, Vertreterin, Briefing mit Kameraflug (`.seq`), Missionsvorschau | Prüfpunkte gegen Orakel |
| 5 Karte sehen | Boden, Hindernisse, Modelle mit Animation, Licht und Schatten, Kamera, Zoom | A1 an festen Kamerapunkten gegen Orakel |
| 6 Roboter | Basis, Roboterbau, Kosten, Auswahl, Befehle, Wegfindung | Test baut und bewegt Robos kopflos; Bauzeit und Wege wie im Original |
| 7 Kampf | Waffen aus A1, Gegner, Booster, Sieg und Niederlage, Bericht, Speichern | Autopilot gewinnt A1 ohne Eingriffe |
| 8 Vorspann | Logos und Videos (Indeo 5), Untertitel, `intro.scr`; Einstellung "Filme überspringen", Standard an | Bilder und Ton gegen ffmpeg |

Schritt 8 steht im Spiel vorn, wird aber zuletzt gebaut: Filme sind standardmäßig übersprungen und halten sonst niemanden auf.

### Karten

Epic #5277. Angelegt und nacheinander gesperrt: #5278 (Schritt 1), #5279 (Schritt 2), #5280 (Schritt 3).

Schritte 4 bis 8 sind #5291 bis #5295, ebenfalls Kinder von #5277 und nacheinander gesperrt (Schritt 4 wartet auf #5280).

Meilenstein 2 (Red Star 2 bis 16) ist Epic #5312 mit der Zerlegungskarte #5313 (wartet auf #5295). Meilenstein 3 (Terraflux, Finale, danach Komfort und Release) ist Epic #5314 mit der Zerlegungskarte #5315 (wartet auf #5312).

## Meilenstein 2: Red Star 2 bis 16

Epic #5312, zerlegt am 19.12.2026 (#5313). Die Karten laufen in dieser Reihenfolge, jede ist durch die vorige gesperrt. Jede Missionskarte ist fertig, wenn der Autopilot ihre Missionen mit echten Eingaben gewinnt, ab dem Spielstand nach der Mission davor. Seit dem 23.12.2026 ist der Meilenstein fertig: alle 16 Missionen von Red Star, die Filme und der Abspann.

| Teil | Inhalt | Karte |
|---|---|---|
| 1 | Jede Mission lädt mit Basen, Mitteln und Teilen; Basen nehmen Schaden | #5456 |
| 2 | Mission 2: Rechner mit Basis, Homing Missile, Pulse Gun (`ai_a2`) | #5457 |
| 3 | Mission 3: Alien-Boni, Caterpillar (`ai_a3`) | #5458 |
| 4 | Mission 4: Konvoi, Schalter und Tore, Mine Spreader | #5459 |
| 5 | Einkauf 1: Spion, Professor, Booster | #5460 |
| 6 | Einkauf 2: Basis- und Fertigungs-Upgrades, Erfindungen, Spielautomat | #5463 |
| 7 | Missionen 5 und 6: Wasser, Gebläse, Magneton, Heavy 4-Legs (`ai_a5`) | #5464 |
| 8 | Missionen 7 und 8: 4-Tires, Oiler, Tunnel (`ai_a8`) | #5465 |
| 9 | Missionen 9 und 10: Force Field, Amphibian, schwebende Festung (`ai_a9`, `ai_a10`) | #5466 |
| 10 | Missionen 11 und 12: Cubes, Jagd ohne Basen (`ai_a11`) | #5547 |
| 11 | Missionen 13 und 14: Nuke, Schienenwagen, Kangaroo, Snail (`ai_a13`, `ai_a14`) | #5548 |
| 12 | Mission 15: Alien-Waffen, Wirbelsturm, Infector, Tarnung (`ai_a15`) | #5549 |
| 13 | Mission 16: Alien-Mission, Abspannfilme, Ende der Kampagne (`ai_alien`) | #5550 |

Die Missionen 4, 6, 7 und 12 haben keine eigene KI-Datei in der Exe (belegt an den Dateinamen in `rr_soft.exe`, `exploration.md`).

## Nach Meilenstein 1

1. Red Star 2 bis 16: je Mission Regeln und KI aus der Exe, neue Waffen und Beine, Autopilot bis dorthin.
2. Einkauf zwischen den Missionen (Spion, Professor, Booster, Erfindungen, Spielautomat).
3. Terraflux 1 bis 16, Alien-Finale, Abspann.
4. Mehrspieler (`dm1` bis `dm9`), Editor.
5. Moderne Steuerung, freie Auflösung, Launcher, Setup, CI, Release.

## Offen

- Takt der Spiellogik: die Fertigung läuft in Takten (`exploration.md`, „Bauen“), der Strudel der Basis am Bild (`oracle.md`). Das Laufen ist gemessen (`exploration.md`, „Laufen“), Schießen und KI: in Schritt 7 messen.

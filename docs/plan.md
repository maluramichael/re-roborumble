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

Meilenstein 2 (Red Star 2 bis 16) ist Epic #5312 mit der Zerlegungskarte #5313 (wartet auf #5295). Meilenstein 3 (Terraflux, Finale) ist Epic #6644, zerlegt mit #5315; das frühere Epic #5314 ist verworfen.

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

## Meilenstein 3: Terraflux 1 bis 16

Epic #6644, zerlegt am 27.12.2026 (#5315). Die Karten laufen in Spielreihenfolge, jede ist durch die vorige gesperrt. Fertig heißt wie bei Meilenstein 2: der Autopilot gewinnt die Missionen mit echten Eingaben, ab dem Spielstand nach der Mission davor. Am Ende spielt er beide Kampagnen vom Start bis zum Abspann.

Für 0.2.0 sind Missionen 1 bis 7 spielbar. Nach dem Sieg in Mission 7 folgt die Einsatzbesprechung für Mission 8. Die Missionen 8 bis 16 laden ohne ihre Missionsregeln und Gegner. Aus #6649 wurde die eigenständige Bonusmission Storm Drain.

**Der Mensch ist hier Spieler 1** (an den Karten belegt): in `b-01`, `b-03` und `b-13` steht nur die zweite Basis der `.lgd`, und die Roboter mit Red-Star-Teilen gehören in den `.ir` Spieler 0. Die 16 Aufbauten stehen in [terraflux.md](terraflux.md).

Setup und Takt der Missionen stehen in `rr_soft.exe` in der zweiten Hälfte (ab Eintrag 20) der Tabellen `0x52f4f0` und `0x52f420`, die Schalter in `0x52f590`:

| Mission | Setup | Takt | KI-Datei | Karte |
|---|---|---|---|---|
| 1 | `0x5015b0` | `0x5014a0` | | #6645 |
| 2 | `0x502130` | `0x501630` | `ai_b2` | #6646 |
| 3 | `0x502850` | `0x502700` | | #6646 |
| 4 | `0x503090` | `0x502910` | `ai_b4` | #6647 |
| 5 | `0x506240` | `0x503260` | `ai_b5` | #6647 |
| 6 | `0x507230` | `0x5064f0` | | #6648 |
| 7 | `0x507d60` | `0x5075a0` | `ai_b7` | #6648 |
| 8 | `0x508cc0` | `0x507ea0` | | Offen |
| 9 | `0x509440` | `0x508e30`, Schalter `0x5093a0` | `ai_b9` | #7726 |
| 10 | `0x50ac70` | `0x509590` | `ai_b10` | #6650 |
| 11 | `0x50b370` | `0x50ace0` | | #6650 |
| 12 | `0x50d3c0` | `0x50c1f0`, Schalter `0x50ca50` | `ai_b12` | #6651 |
| 13 | `0x50fb00` | `0x50f8f0` | | #6651 |
| 14 | `0x511520` | `0x50fb90` | | #6652 |
| 15 | `0x5137d0` | `0x511ab0` | `ai_b15` | #6652 |
| 16 | `0x5166b0` | `0x513ee0`, Schalter `0x515ec0` | `ai_alien` | #6653 |

Die Zuordnung der KI-Dateien folgt den Dateinamen in der Exe (**angenommen**). Mission 16 teilen sich beide Seiten: `b-16` und `a-16` haben dieselbe Karte, dieselben Auslöser, Lichter, Basen und Roboter (Dateien verglichen).

## Komfort und erstes Release

Epic #6654, unabhängig von Terraflux: das erste Release wartet nicht auf die zweite Kampagne.

| Inhalt | Karte |
|---|---|
| Release 0.1.0: Installer auf `anvil::setup`, Release-Build, Projektseite | #6655 |
| Musik, Stimmen, Ton nach Entfernung | #6656 |
| Menü im Spiel, Optionen, Hilfe, Pause, offene Zeilen der Fortschrittsliste | #6657 |
| Vollbild, freie Auflösung mit skalierter Oberfläche | #6658 |
| Moderne Steuerung als Option | #6659 |

## Danach

Mehrspieler auf `dm1` bis `dm9` (#6660, nach Terraflux), dann der Karteneditor (#6661). Beide Karten zerlegen zuerst.

## Offen

- Takt der Spiellogik: die Fertigung läuft in Takten (`exploration.md`, „Bauen“), der Strudel der Basis am Bild (`oracle.md`). Das Laufen ist gemessen (`exploration.md`, „Laufen“), Schießen und KI: in Schritt 7 messen.

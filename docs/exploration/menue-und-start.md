# Menü, Startablauf, Filme und Missionsvorschau

Part of [exploration.md](../exploration.md).

## Hauptmenü (belegt am Bild des Originals)

Alle Maße in Pixeln bei 640x480, umgesetzt in `engine/game/menu.cpp`.

- Hintergrund `briefing/bg.tga`, Anführer `briefing/a/leader.tga` (Terraflux `briefing/b/`) bei (43, 40), sprechende Figur `briefing/a/<figur>.tga` bei (400, 200), Grün ist durchsichtig. Unten fünf Knöpfe (`g_` grau, `s_` gewählt) in der Reihenfolge der Namen 300 bis 304 aus `lang.ini`; um den gewählten ein gelber Rahmen, dessen Helligkeit sinusförmig mit 20 Bildern Periode schwankt.
- Sprechblasen: Verlauf aus `talk_color1..4`, Rahmen `talk_window_frame` (`adjust.ini`), Zipfel 24 lang und 24 hoch. Figuren sprechen rechtsbündig bis x = 421, die Antworten stehen ab x = 230. Zeilenabstand 19 bei Rede, 25 bei Antworten.
- Bei den Antworten zählt nur die Höhe der Maus, nicht ihre x-Position. Tasten (Pfeile, Enter, Esc) haben im Menü des Originals keine Wirkung.
- Name eines Knopfs nach `talker_desc_timeout` (800 ms) an der Mausposition, Schrift `eusml2`.
- Klickton `wav/menu1.wav`: **vermutet** aus den Aufrufstellen in der Exe, nicht gehört (das Orakel läuft stumm).

## Startablauf (belegt an Videos und Exe)

Die Zustände heißen in `rr_soft.exe` `GUI_MODE_*`, die Sprungtabelle liegt bei `0x4aabe0`.

| Start | Ablauf |
|---|---|
| erster (`LastSidePlayed=0` in `rrumble.ini`) | Logos, Ladebild, Intro-Filme, Präsident, Wahl der Seite, Briefingraum mit der Vertreterin |
| jeder spätere (`LastSidePlayed=1` oder `2`) | Logos, Ladebild, Tore gehen auf, Hauptmenü (Antworten von Zuom IV, ohne Begrüßung) |
| „Neue Kampagne starten“ | Tore schließen, werden schwarz (22 Schritte zu mindestens 60 ms), Intro-Filme, Präsident, Wahl der Seite |

- `GUI_MODE_INTRO` (`0x4e3600`) kehrt sofort zurück, wenn `LastSidePlayed` nicht 0 ist; `GUI_MODE_SELECT_SIDE` (`0x4e4b60`) wählt dann die gespeicherte Seite ohne Bild.
- „Ja“ auf die Frage nach einem neuen Spiel setzt `LastSidePlayed=0` (`0x4cc255`); die Wahl der Seite setzt 1 oder 2.
- Videos (Anfang von [1LJczjHetI0](https://www.youtube.com/watch?v=1LJczjHetI0), [2e0Oc1vEpac](https://www.youtube.com/watch?v=2e0Oc1vEpac), [oLS3Bld2FcE](https://www.youtube.com/watch?v=oLS3Bld2FcE)) zeigen den späteren Start; das Orakel läuft mit `LastSidePlayed=0` und zeigt darum den ersten.
- Das Abschalten wie bei einer Bildröhre am Ende der Logos steckt in `rr-logo.avi` selbst.
- Die Engine merkt die Seite als `last_side` in `roborumble.ini`. Das Ladebild (`loading.tga` mit Balken) zeigt sie nicht: ihr Laden dauert unter einer halben Sekunde und liegt vor dem ersten Logo.

## Filme vor dem Menü (belegt aus der Exe)

Umgesetzt in `engine/game/films.cpp`, gelesen aus `rr_soft.exe` (Start `0x51d9e0`, Intro `0x4e3600`, Wiedergabe `0x4ebfb0`, Überblenden `0x4eb8d8`). Das Orakel kann keine Filme zeigen (sie scheitern dort absichtlich), Bildvergleiche gibt es deshalb nicht.

| Film | Lage (x, y) | Zeilen | Untertitel (Grundlinie) |
|---|---|---|---|
| `topware.avi` | 0, 80 | jede | keine |
| `logo.avi` | 80, 112 | jede | keine |
| `rr-logo.avi` | 0, 60 | jede zweite | keine |
| `intro0.avi` | 0, 60 | jede zweite | `intro0.dsc`, 405 |
| `intro.avi` | 0, 40 | jede zweite | `intro.dsc`, 420 |
| `intro1.avi` | 0, 60 | jede zweite | `intro1.dsc`, 360 |

- „Jede zweite“: jede Filmzeile landet in jeder zweiten Bildschirmzeile, dazwischen bleibt Schwarz; waagerecht 1:1.
- Esc oder Leertaste beendet die laufende Gruppe (Logos bzw. Intro). Die Engine nimmt zusätzlich den Mausklick (eigene Zutat).
- Lief `intro1.avi` bis zum Ende, wartet das Original 4 Sekunden.
- `intro0.avi` und `intro1.avi` sind ganz schwarz: nur Sprecher und Untertitel.
- `.dsc`: erste Zeile `no=N`, dann `<Sekunden> -><Text>`, `@` bricht um, leerer Text löscht. Zeilen um x = 320 zentriert, Abstand Schrifthöhe + 5. Wechsel: der alte Text blendet über 4 Filmbilder nach Schwarz aus, dann der neue über 4 ein.
- Welche Schrift das Original nimmt, ist nicht bestimmt: die Engine nimmt `eusml1` (**vermutet**).
- Die Farbumrechnung macht im Original die Intel-DLL: die Engine rechnet BT.601 mit Schwarz bei 16 (**vermutet**).
- Alle neun Filme bestehen nur aus Schlüsselbildern (ein Band je Ebene, eine Kachel). Der eigene Decoder liefert alle 3845 Bilder und den Ton bitgleich mit ffmpeg 7.1.1 (`tests/test_video.cpp`).
- `outro.avi`, `outro2.avi` und `aliens.avi` gehören in die Kampagne, siehe „Ende der Kampagne“ (`missionen.md`).
- Die GOG-Fassung hat keine Filme (kein `PAK2`): dann beginnt das Programm mit dem Präsidenten.

## Vorspann und Anführerwahl (belegt am Bild des Originals)

Umgesetzt in `engine/game/menu.cpp`.

- Beim ersten Start beginnt das Programm (nach den Filmen) mit dem Gespräch des Präsidenten: acht Sätze aus `intro.scr` (`president_text`, `side_a_text`, `side_b_text`, ein `\` am Zeilenende setzt den Satz fort) vor `intro/prestalk.tga`, weiter mit der linken Maustaste. „Neue Kampagne starten“ führt wieder hierher.
- Sprechblasen des Vorspanns: breiteste Zeile + 41 breit, 20 je Zeile + 21 hoch (die des Gesprächs sind 36 und 18). Präsident: linke obere Ecke (190, 260), Zipfel links. Anführer a: rechte obere Ecke (451, 130); Anführer b: rechte untere Ecke (431, 441).
- Danach `intro/cyl.tga` mit „Wählen Sie einen Anführer“ (`lang.ini` 0 bis 2, `bigfont`); unter der Maus der Name der Seite (506 Firepower, 507 Brainpower). Oben Red Star, unten Terraflux. Die genauen Klickflächen des Originals sind nicht gemessen, die Rechtecke in `menu.cpp` sind **vermutet**.
- Terraflux nutzt `briefing/b/` (`leader.tga` hat grünen Hintergrund), die Namen 310 bis 314 und `b-*.dlg`.

## Missionsvorschau (belegt am Bild des Originals)

`lev-a-N.seq`: erste Zeile die Anzahl, dann je Kamera `Blickrichtung Neigung x y z 90`. Die erste Kamera zeigt das Briefing nicht (**vermutet**: Kamera beim Missionsstart). `OPEN_LEVEL_PREVIEW` zeigt die zweite, jedes `ADVANCE_LEVEL_PREVIEW` die nächste. Die Ansichten stehen still, es gibt keine Kamerafahrt. Die sechste Zahl hatte keine sichtbare Wirkung.

- Fenster 180x135 ab (271, 73).
- Winkel in 256stel einer Umdrehung. Neigung 0 blickt senkrecht nach unten, A1 nutzt -35 (49 Grad).
- (x, y) ist der Bodenpunkt in der Fenstermitte, eine Zelle misst 200. Der Abstand des Auges entlang der Blickachse ist -z.
- Brennweite 180 Pixel waagrecht, 168,75 senkrecht.
- Blickrichtung 0: rechts ist +x, unten ist +y. Mit wachsender Blickrichtung dreht sich die Karte im Uhrzeigersinn.
- Texturen liegen mit u nach +x und v nach +y in der Zelle. Außerhalb der Karte ist es schwarz.

Gemessen mit Probekarten in der Kopie des Orakels: in `maps/a-01` die Bodentexturen durch ein Schachbrett ersetzt, `.lts` ohne Lichter, `Ambient=255`, die `.map` mit einzelnen Hindernissen in allen Drehungen. Die Engine liest dieselben Dateien und trifft Zellgrenzen, Kartenrand, Senken und Umrisse.

**Boden:** eine Höhe je Gitterpunkt, z = -75 x Stufe (Byte 6 der Zelle, deren linke obere Ecke der Punkt ist), außerhalb der Karte 0. Jede Zelle sind zwei Dreiecke, geteilt von links oben nach rechts unten.

Vergleich auf der echten A1 und B1 (Prüfpunkte `br-1`, `br-2`, `b-br-1`, `b-br-2`, Stand 2026-12-18), ohne Licht und Schatten, nur im Vorschaufenster:

| Prüfpunkt | abweichende Pixel | nach einem Helligkeitsfaktor je Kanal | nach Faktor je 8x8-Feld | beste Verschiebung |
|---|---|---|---|---|
| `br-1` | 72 % | 21 % (0,44 0,37 0,24) | 11 % | (0, 0) |
| `br-2` | 72 % | 8 % (0,20 0,23 0,05) | 4 % | (0, 0) |
| `b-br-1` | 79 % | 32 % (0,33 0,31 0,21) | 11 % | (0, 0) |
| `b-br-2` | 72 % | 25 % (0,35 0,27 0,09) | 12 % | (0, 0) |

„Abweichend“ heißt mehr als 24 in einem Farbkanal. „Beste Verschiebung“: das Engine-Bild wurde um bis zu 3 Pixel verschoben und der örtliche Kontrast korreliert; ohne Verschiebung passt es überall am besten.

Mit Licht, Schatten und Texturstufen (`grafik.md`) weichen am ganzen Bild ab (Stand 2026-12-20): `br-1` 0,601 %, `br-2` 0,373 %, `b-br-1` 0,801 %, `b-br-2` 0,632 %. Bei `b-br-2` sind die acht Startroboter der `.ir` ausgenommen.

Offen:

- Startroboter, Basis (Strudel) und Effekte sind keine Hindernisse, sie fehlen in der Vorschau noch. In `b-br-1` liegen allein auf der Basis rund 0,40 Prozentpunkte.
- In `b-br-2` sind die Rohre am oberen Rand der Grube noch etwas heller als im Original. Es ist die Deckfläche des Standbilds `11still` (Zelle 16,8). Seit die Ecken ihre Normale teilen (`grafik.md`), ist der Abstand kleiner, der Rest ist nicht erklärt.
- Von den animierten Hindernissen zeichnet das Original immer auch den beweglichen Teil (`0x4a7cb0`), mit eigenem Licht aus sechs Richtungen und um `level` und `disp_x/y` aus `obstcls.ini` versetzt. Die Engine zeichnet ihn seit ROB-5475 überall: die Missionsansicht bewegt ihn (`grafik.md`, „Bewegung“), die Vorschau zeigt ihn im Ruhebild (erstes Bild der `.msa`, Tick 0). In `b-br-2` liegen die beiden `11ani` der Grube (Zellen 16,8 und 22,8) in einem Feld von 50 x 19 Pixeln; darin weichen 14,3 % der Pixel ab (>24 je Kanal), mittlerer Abstand 6,03 (ohne den beweglichen Teil 17,8 % und 7,39). Der Rest dort ist der rote Rand der Grube, der im Bild des Originals eine Zeile höher liegt (**nicht erklärt**).

# Ton

Part of [exploration.md](../exploration.md).

## Ton

Alles aus `rr_soft.exe` gelesen (ROB-6656), angehört ist nichts, die Testläufe sind stumm. Belege: `tests/test_sound.cpp`.

### Musik

Die Titel sind Spuren der CD, das Original spielt sie über MCI (`0x4e8488`). `0x4e8740` (Modus, Missionsnummer ab 0) wechselt sie und tut nichts, wenn der Modus schon läuft. Meldet MCI das Ende (`0x404b80`), entscheidet `0x4e8690`, wie es weitergeht. Die Nummern stehen in `adjust.ini`: `menu_track_no` 2, `first_game_track` 3, `last_game_track` 9.

| Bildschirm | Spur | Stelle |
|---|---|---|
| Logos, Intro und alle anderen Filme | keine, der Film stoppt die Musik | `0x4ebfb0` (Aufruf `0x4ec099`) |
| erster Start: Präsident und Wahl der Seite | keine | erst das Versteck setzt den Modus |
| Hauptmenü, Versteck, Professor, Briefing, Auswertung | 2, in Schleife | `0x4d13b0` |
| Mission | 3 + (Mission - 1) mod 7, danach die nächste, nach 9 wieder 3 | `0x4045cd` |
| Abspann | 8, in Schleife | `0x5193f0` (Aufruf `0x519447`) |

| Mission | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 10 | 11 | 12 | 13 | 14 | 15 | 16 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| erste Spur | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 3 | 4 |

- Eine verlorene Mission, die neu beginnt, behält die laufende Musik: der Modus ist noch derselbe.
- Ein Netzspiel beginnt mit Spur 3 (`0x411667`). Die Karten ohne Regeln im Teleporter nehmen dieselbe.
- Die Engine liest `MUSIC/Track02.ogg` bis `Track09.ogg` im Spielordner oder in `DATA`, wohin sie das Setup von GOG legt. Fehlen sie, bleibt es still, mit einer Zeile im Log. Von der CD selbst spielt sie nicht.
- **Lautstärke:** `MusicVolume` in `rrumble.ini` (Vorgabe 30) ist der Anteil am Regler der CD im Mixer, gleichmäßig von 0 bis 100. In der Engine `music_volume` in `roborumble.ini`.

### Stimmen

**Es gibt keine.** `WAV.PAK` hat 89 Klänge, alle in `wav/`, keiner ist Sprache. Keine Zeile der elf `.dlg` nennt einen Klang, und `0x51c6f0` lädt nur die Effekte. Die Figuren sprechen allein im Text.

### Klänge ohne Ort

`0x51b3b0` (Nummer, Lautstärke, Panorama, Schleife). Lautstärken sind Hundertstel Dezibel, wie DirectSound sie nimmt. Dazu kommen `sound_fx_volume` (-100) und der Regler der Effekte. Klingt derselbe noch, beginnt er von vorn. So klingen Menü, Bauschirm, Befehle, Meldungen und Wetter. Leiser sind `teksty` am Fortschritt des Baus (`scanner_volume`, -500) und der Regen (`rain_volume`, -300).

Der Regler (`SoundFXVolume`, Vorgabe 95, `0x51d6d0`) nimmt 2^((1300 - 13 · Wert) / 100) weg, der Exponent ganzzahlig: 95 kostet 0,01 dB, 30 kostet 5,12 dB, 0 kostet 81,92 dB. In der Engine `sound_volume` in `roborumble.ini`.

### Klänge mit Ort

`0x51b860` startet sie, `0x51b1cc` rechnet Lautstärke und Panorama, in jedem Bild neu (`0x51bd40`).

- **Lautstärke:** min(0, 200 - d² · 0,00015 · 1,2) mit d als Abstand zum Kamerapunkt in seiner Höhe. In der Entfernung 1000 also voll, bei 2000 fehlen 5,2 dB, bei 4000 26,8 dB. Unter -4000 schweigt ein Klang, über -3000 kommt er wieder (`sound_attenuation`, `sound_stop_volume`, `sound_start_volume`).
- **Panorama:** `sound_pan_level` (-5000) mal dem Anteil, um den der Ort vom Auge aus rechts liegt. Bei DirectSound macht ein negativer Wert links lauter: **das Original vertauscht die Seiten.** Was rechts im Bild liegt, kommt von links. `reverse_stereo` in `adjust.ini` dreht das um, in der Engine die gleichnamige Einstellung; Vorgabe ist das Original.
- `0x51ba60` bindet einen Klang an etwas, das sich bewegt: Raketen, Kugeln des Infectors, Seelen.
- Solange die Einstellungen offen sind, schweigen sie.

| Klang | Wann und wo | Stelle |
|---|---|---|
| der des Kopfs | beim Schuss am Robo | oben |
| `expl_big` | ein Robo wird zerstört | `0x43c42b`, `0x440083` |
| `expl_bas` | eine Basis verliert eine Stufe, beim Fall zweimal | `0x41e4b7`, `0x41e893`, `0x41e8f1` |
| `bounce` | ein Trümmerteil setzt mit Tempo 1 oder mehr auf | `0x48cda4` |
| `ricoch1`, `ricoch2` | am Opfer der Chain Gun, 35 Takte nach dem Treffer, je Takt 1 zu 20 | `0x43a60d` |
| `luski` | danach einmal | `0x43a513` |
| `liquid` | ein Robo am Boden kommt aus dem Trockenen in Wasser oder Säure | `0x43a965` |
| `colision` | Magnetkopf trifft einen Robo (am Schützen), Geworfener prallt auf | `0x446b5f`, `0x497221` |
| `forcest` | ein Kraftfeld entsteht, an beiden Robos | mit jeder neuen Verbindung |
| `nuke` | auch bei jeder Bombe der verstärkten Nuke | `0x49d2b4` |
| `scanner` | ein Robo wird fertig: der eigene ohne Ort, andere an ihrer Basis | `0x4789d9` |
| `money` | die Seele beginnt zu wachsen, geht mit ihr mit | `0x4f480f` |
| `gate`, `but-on`, `but-stop` | Tor setzt sich in Gang, Schalter gedrückt, losgelassen (der des Ventilators nur losgelassen) | `0x4a94a8`, `0x4eabbd`, `0x4eab60`, `0x4eb45c` |
| `air-in`, `air-out`, `steam` | Pumpen (`11ani`, `11still`) und Dampf (`AIR-SMOK`) im Takt aus `obstcls.ini` | `0x4a8201`, `0x45d900` |

- **Treffer und kleine Explosionen sind stumm:** ihr Klang `0x34` wird nie geladen, ebenso die der Beine.
- **Hindernisse:** ein Klang beginnt, sobald (Bild + `soundStartFrame`) durch `soundFrameCnt` teilbar ist, mit `soundAttenuation` als Lautstärke. Die Ventilatoren (`18ani`, `19ani`) haben keine `soundFrameCnt` und bleiben stumm. Gleiche Hindernisse, die alle bis 2000 auseinanderliegen (`static_sound_identity_dist`), klingen einmal in ihrer Mitte (`0x4a6570`).
- **Angenommen:** ein Takt je Bild auch für den ruhenden Teil der Pumpe; das Original zählt dort jedes zweite gezeichnete Bild.
- **Nicht nachgebaut:** `throwmin` der fliegenden Mine, die es in der Engine nicht gibt.
- Filme behalten ihre eigene Lautstärke. **Angenommen**, das Original spielt sie über Video für Windows.

# re-roborumble

Eigene Engine für Robo Rumble (Metropolis Software / TopWare, 1998) in C++. Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Stand: Kampagne Red Star 1 bis 16 mit Filmen und Abspann; Logos und Intro (eigener Indeo-5-Decoder, standardmäßig übersprungen), Vorspann, Seitenwahl, Briefing von Mission 1 mit Vorschau (Boden und Hindernisse mit Licht und Schatten), Hauptmenü, Missionsansicht von A1 (Kamera, Basen mit Strudel; Roboter auswählen und befehlen; Baubildschirm, Geld, Meldungen; Sieg und Niederlage, Abschlussbericht, Speichern und Laden), beide Renderer, Hintergrundmodus, Tests und Orakel; ein Autopilot-Test (`tests/test_game.cpp`) gewinnt A1 vom Programmstart an nur mit Eingaben.

## Regeln

- Basisbranch `master`, nur eigene Dateien per Pfad committen (`git add <pfade>`). Keine Merge-Commits, kein Force-Push.
- Alles Eingecheckte ist öffentlich, auch diese Datei: keine Zugangsdaten, Rechnernamen, internen Adressen oder Benutzerpfade (Playbook Abschnitt 33). Was nicht raus soll, liegt unter `.local/` oder in `CLAUDE.local.md`.
- `origin` hat zwei Push-Adressen: den eigenen Server und das öffentliche GitHub-Repo, ein `git push origin` geht an beide. Immer `git push origin`, also auf beide (seit 20.12.2026, Playbook Abschnitt 15).
- Bauen und testen nur über `pwsh -File tools/build.ps1`, prüfen über `pwsh -File tools/check.ps1`. Auf dem Mac: `sh tools/build-mac.sh -t` und `sh tools/check.sh`, was nur Windows prüft steht in `docs/macos.md`. Spieldaten unter `.local/game/` (CD oder installiert), auf dem Mac auch `~/Games/roborumble`, GOG-Fassung unter `.local/game-gog/`.
- Spiel- und Testläufe nur im Hintergrundmodus (`ROBORUMBLE_BACKGROUND=1`).
- Vor jeder Vermutung, wie das Original etwas macht, im Ghidra-Projekt nachsehen (`../re-roborumble-ghidra`, eigenes privates Repo, vorher `git pull`): `uv run tools/ghidra.py find <Adresse|Name>`. Neue Funde sofort zurückschreiben (`tools/ghidra.py name`, `comment`, Strukturen in `types/`), Vermutungen mit `assumption:` markieren. Nichts daraus kommt in dieses Repo außer der eigenen Beschreibung mit Adresse in `docs/`.
- Nie einchecken: Spieldateien, entpackte Archive, Exes, DLLs, Speicherabbilder.
- `docs/` auf Deutsch mit echten Umlauten, ohne Em-Dashes. README, LICENSE und THIRD_PARTY.md englisch. Belegt und vermutet trennen.
- Python nur über `uv run --no-project python -I`.
- Such-, Build- und Parallelläufe über Daten oder Exe setzen eine harte Speichergrenze: in Python `guard.limit()` aus `tools/guard.py`.
- Prozesse nur über die eigene PID beenden, nie nach Namensmuster.

## Wo was liegt

| | |
|---|---|
| Aufbau der Engine | `docs/architecture.md`, Code in `engine/`, `app/`, `tests/` |
| macOS-Build, Grenzen | `docs/macos.md`, `tools/build-mac.sh` |
| Launcher (`re-roborumble-launcher`) | `launcher/` auf anvil (`docs/launcher.md` dort); jede Einstellung und jeder Schalter braucht ein Feld, sonst rot (`tests/test_launcher.cpp`); Titelbild ist ein Screenshot (`docs/images/army.jpg`), Schriftzug und Icon neu mit `launcher/art/render.ps1` |
| Galerie im README | `tools/shots.ps1` nach `tools/build.ps1`, Liste `docs/images/shots.txt`, Szenen in `tests/test_gallery.cpp`; nach sichtbaren Änderungen neu aufnehmen und die Bilder ansehen |
| Funktionen und Fortschritt | `progress/features.txt`, `tools/progress.py --record` nach einem vollen Testlauf |
| Plan, Meilenstein 1 | `docs/plan.md` |
| Formate, Fassungen, Exe | `docs/exploration.md` |
| Funktionen, Globale und Strukturen der Original-Exe | `../re-roborumble-ghidra` (privat, nie öffentlich) |
| Missionen, Teile, Regeln | `docs/spielwissen.md` |
| Fremdprojekte und Lizenzen | `docs/quellen.md` |
| PAK lesen und entpacken | `tools/pak.py` |
| Modelle und Karten prüfen | `tools/formats.py` |
| Karte von oben zeichnen (Leseprobe) | `tools/render_map.py` |
| Original unsichtbar starten, Bilder abgreifen | `tools/oracle.ps1`, `tools/oracle/`, `docs/oracle.md` |
| Prüfpunkte und Bildvergleich | `docs/slice.md`, `tools/oracle_compare.py` |
| Tests | `uv run --no-project python -I tools/test_pak.py`, `.../test_formats.py`, `.../test_oracle_compare.py`, `.../test_oracle_guard.py` (nach dem Build), `.../guard.py` |

Gemeinsames Handbuch im Nachbarordner `../re-playbook` (`HANDBUCH.md`, `templates/`).

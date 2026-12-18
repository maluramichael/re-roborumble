# re-roborumble

Eigene Engine für Robo Rumble (Metropolis Software / TopWare, 1998) in C++. Sie liest die Original-Spieldaten und baut das Spiel nach: kein Code aus der Original-Exe, keine Hooks, keine Original-DLLs. Stand: Exploration, noch keine Engine.

## Regeln

- Basisbranch `master`, nur eigene Dateien per Pfad committen (`git add <pfade>`). Keine Merge-Commits, kein Force-Push.
- Alles Eingecheckte ist öffentlich, auch diese Datei: keine Zugangsdaten, Rechnernamen, internen Adressen oder Benutzerpfade (Playbook Abschnitt 33). Was nicht raus soll, liegt unter `.local/` oder in `CLAUDE.local.md`.
- `origin` ist der eigene Server. GitHub kommt erst nach der ersten Freigabe als zweite Push-Adresse dazu, danach nur nach großen Wellen pushen (Playbook Abschnitt 15).
- Nie einchecken: Spieldateien, entpackte Archive, Exes, DLLs, Speicherabbilder.
- `docs/` auf Deutsch mit echten Umlauten, ohne Em-Dashes. README, LICENSE und THIRD_PARTY.md englisch. Belegt und vermutet trennen.
- Python nur über `uv run --no-project python -I`.
- Such-, Build- und Parallelläufe über Daten oder Exe setzen eine harte Speichergrenze: in Python `guard.limit()` aus `tools/guard.py`.
- Prozesse nur über die eigene PID beenden, nie nach Namensmuster.

## Wo was liegt

| | |
|---|---|
| Plan, Meilenstein 1 | `docs/plan.md` |
| Formate, Fassungen, Exe | `docs/exploration.md` |
| Missionen, Teile, Regeln | `docs/spielwissen.md` |
| Fremdprojekte und Lizenzen | `docs/quellen.md` |
| PAK lesen und entpacken | `tools/pak.py` |
| Modelle und Karten prüfen | `tools/formats.py` |
| Karte von oben zeichnen (Leseprobe) | `tools/render_map.py` |
| Tests | `uv run --no-project python -I tools/test_pak.py`, `.../test_formats.py`, `.../guard.py` |

Gemeinsames Handbuch im Nachbarordner `../re-playbook` (`HANDBUCH.md`, `templates/`).

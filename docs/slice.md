# Slice: Prüfpunkte gegen das Original

Meilenstein 1 aus `plan.md`, in Spielreihenfolge. Ein Schritt ist erst fertig, wenn die Engine an seinen Prüfpunkten dem Original gleicht. Die Bilder des Originals entstehen mit `tools/oracle/scenarios/start.txt` (`oracle.md`) und bleiben lokal, sie werden nie eingecheckt.

| Prüfpunkt | Was man sieht | Schritt | Engine |
|---|---|---|---|
| `01-vorspann` | Gespräch mit dem Präsidenten, Porträts beider Anführer, Hinweis „Weiter mit linker Maustaste" | 3 | gleicht (`briefing.txt`) |
| `02-anfuehrer` | „Wählen Sie einen Anführer" | 4 | gleicht (`briefing.txt`) |
| `03-gespraech` | Gesprächsrahmen mit Konto ($2 500 000), Vertreterin spricht, fünf Figuren unten | 4 | gleicht (`briefing.txt`) |
| `04-hauptmenue` | Zuom IV mit den fünf Menüpunkten | 3 | gleicht (unter 0,2 % abweichende Pixel, `menu.txt`) |
| `05-missionsfrage` | Antwortmenü bei der Vertreterin | 4 | gleicht (`briefing.txt`) |
| `06-a1-start` | Mission A1: Basis mit Strudel, Geld 1600, Übersichtskarte, Energieleiste | 5 | steht, unter 1 % (`mission.txt`, siehe `exploration.md`, „Missionsansicht“) |
| `07-a1-bau` | Baubildschirm mit Teilen, Preis 200 | 6 | steht, 1,4 % in den Modellen (`build.txt`, siehe `exploration.md`, „Baubildschirm“) |

Vergleich:

```sh
uv run --no-project python -I tools/oracle_compare.py <Ordner Original> <Ordner Engine>
```

Ein Bild fällt durch, wenn mehr als 1 % der Pixel in einem Farbkanal um mehr als 24 abweichen, Masken ausgenommen.

## Hauptmenü im Einzelnen

`tools/oracle/scenarios/menu.txt` hält 17 Zustände des Menüs im Original fest (Begrüßung, Hauptmenü, Namen der fünf Knöpfe, Beenden, Laden, Mehrspieler, die anderen vier Figuren). Der Testfall `menu_runs_and_renders` rendert dieselben Zustände nach `.local/bin/menu-shots`:

```sh
uv run --no-project python -I tools/oracle_compare.py .local/oracle/runs/menu-<Zeit> .local/bin/menu-shots
```

Stand 2026-12-18: alle 17 Bilder unter 0,2 % abweichende Pixel.

## Vorspann, Seitenwahl und Briefing

`tools/oracle/scenarios/briefing.txt` geht vom Vorspann über die Wahl von Red Star bis durch das Briefing von A1, `briefing-b.txt` dasselbe für Terraflux. Der Testfall `briefing_leads_to_the_preview` rendert dieselben Zustände nach `.local/bin/briefing-shots`:

```sh
uv run --no-project python -I tools/oracle_compare.py .local/oracle/runs/briefing-<Zeit> .local/bin/briefing-shots
```

Stand 2026-12-18: alle 15 Bilder unter 1 % abweichende Pixel, die vier Ansichten der Vorschau mit Licht und Schatten eingeschlossen. Ausgenommen sind in `b-br-2` nur die acht Startroboter, die noch nicht gezeichnet werden (ROB-5293). Die Zahlen stehen in `exploration.md`, Abschnitt „Missionsvorschau“.

## Beobachtungen am Ablauf

- Nach dem Vorspann läuft die Kampagne bereits. „Neue Kampagne starten" im Hauptmenü fragt nach und beginnt sie neu.
- Die Mission startet über die Vertreterin („Ich will mit der Mission beginnen"), nicht über das Hauptmenü.
- Ein Robo MG + 2-Bein A kostet 200 und wird in der Basis gefertigt.

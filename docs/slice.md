# Slice: Prüfpunkte gegen das Original

Meilenstein 1 aus `plan.md`, in Spielreihenfolge. Ein Schritt ist erst fertig, wenn die Engine an seinen Prüfpunkten dem Original gleicht. Die Bilder des Originals entstehen mit `tools/oracle/scenarios/start.txt` (`oracle.md`) und bleiben lokal, sie werden nie eingecheckt.

| Prüfpunkt | Was man sieht | Schritt | Engine |
|---|---|---|---|
| `01-vorspann` | Gespräch mit dem Präsidenten, Porträts beider Anführer, Hinweis „Weiter mit linker Maustaste" | 3 | offen |
| `02-anfuehrer` | „Wählen Sie einen Anführer" | 4 | offen |
| `03-gespraech` | Gesprächsrahmen mit Konto ($2 500 000), Vertreterin spricht, fünf Figuren unten | 4 | offen |
| `04-hauptmenue` | Zuom IV mit den fünf Menüpunkten | 3 | gleicht (unter 0,2 % abweichende Pixel, `menu.txt`) |
| `05-missionsfrage` | Antwortmenü bei der Vertreterin | 4 | offen |
| `06-a1-start` | Mission A1: Basis mit Strudel, Geld 1600, Übersichtskarte, Energieleiste | 5 | offen |
| `07-a1-bau` | Baubildschirm mit Teilen, Preis 200 | 6 | offen |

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

Noch nicht gebaut: der Einstieg über Präsident und Wahl des Anführers (`01-vorspann`, `02-anfuehrer`). Die Engine beginnt direkt bei der Begrüßung durch Zuom IV, auf der Seite Red Star.

## Beobachtungen am Ablauf

- Nach dem Vorspann läuft die Kampagne bereits. „Neue Kampagne starten" im Hauptmenü fragt nach und beginnt sie neu.
- Die Mission startet über die Vertreterin („Ich will mit der Mission beginnen"), nicht über das Hauptmenü.
- Ein Robo MG + 2-Bein A kostet 200 und wird in der Basis gefertigt.

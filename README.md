# re-roborumble

<!-- links:start -->
[![Support me on Ko-fi](https://malura.de/assets/badge/kofi.svg)](https://malura.de/go/kofi?ref=re-roborumble) [![Check out my page](https://malura.de/assets/badge/malura.svg)](https://malura.de/go/site?ref=re-roborumble)
<!-- links:end -->

An own engine for Robo Rumble (Metropolis Software / TopWare, 1998), to be written in C++ for Windows XP and later. It will read the data files of your own copy of the game. It contains no code from the original executables and no game data.

## Status

Early exploration. There is nothing to play yet: no window, no menu, no engine. What exists:

- a reader for the game's PAK archives
- checks for the model and animation formats
- a script that draws a mission map from above
- notes on the file formats and a plan up to the end of the first mission

## Tools

The tools are Python scripts run with [uv](https://docs.astral.sh/uv/). They need your own installation of the game. The German CD release and the German GOG version 1.08 were compared and hold the same data apart from one setting.

```
uv run --no-project python -I tools/pak.py extract "<game folder>/DATA/DATA/PAK" .local/pak
uv run --no-project python -I tools/formats.py .local/pak
uv run --no-project python -I tools/render_map.py .local/pak a-01 .local/a-01.png
```

The extracted files stay on your machine; do not commit them.

## Documentation

The notes are in German.

- [docs/exploration.md](docs/exploration.md): file formats, versions, the original executable
- [docs/plan.md](docs/plan.md): the way to a playable first mission
- [docs/spielwissen.md](docs/spielwissen.md): missions, parts and rules, with sources
- [docs/quellen.md](docs/quellen.md): existing projects and their licenses

## Legal

Robo Rumble and its trademarks belong to their respective rights holders. This project is not affiliated with or endorsed by them. Licensed under Apache-2.0, see `LICENSE` and `NOTICE`.

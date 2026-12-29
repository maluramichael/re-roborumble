"""One unattended run of the original (invisible and silent, see docs/oracle.md). Needs tools/build.py first.

    uv run --no-project python -I tools/oracle.py --scenario tools/oracle/scenarios/menu.txt [--name menu]
        [--seconds 120] [--game <GOG DATA folder>] [--real-clock] [--fps 60] [--rate 60]

Pictures and logs go to .local/oracle/runs/<name>-<time>/. Exit code of tools/oracle/runner.cpp: 0 good. Windows only.
"""
from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import machine
from machine import REPO


def game_folder(repo: Path = REPO) -> Path:
    """The DATA folder of the GOG copy. A worktree has no game data of its own: take that of the main work tree."""
    game = repo / ".local/game-gog/DATA"
    return game if (game / "rr_soft.exe").is_file() else machine.main_worktree(repo) / ".local/game-gog/DATA"


def prepare(game: Path, copy: Path, shim: Path) -> None:
    """The game gets a folder of its own, its settings fresh every run. The big files are copied once."""
    (copy / "PAK").mkdir(parents=True, exist_ok=True)
    for file in ["rr_soft.exe", "rrpak.lst", *(f"PAK/{f.name}" for f in (game / "PAK").iterdir() if f.is_file())]:
        if not (copy / file).is_file():
            shutil.copy2(game / file, copy / file)
    shutil.copy2(REPO / "tools/oracle/rrumble.ini", copy / "rrumble.ini")
    shutil.copy2(shim, copy / "DDRAW.dll")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--scenario", type=Path, required=True)
    p.add_argument("--name", default="")
    p.add_argument("--seconds", type=int, default=120)
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--real-clock", action="store_true")
    p.add_argument("--fps", type=int, default=60, help="frames per second of real time, at most")
    p.add_argument("--rate", type=int, default=60, help="frames per second of game time (virtual clock)")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        sys.exit("tools/oracle.py starts the original game, that only works on Windows")
    name = o.name or o.scenario.stem
    game = o.game.resolve() if o.game else game_folder()
    if not (game / "rr_soft.exe").is_file():
        sys.exit(f"rr_soft.exe of the GOG copy not found in {game}")
    built = REPO / ".local/build/tools/oracle/Release"
    runner, shim = built / "oracle_runner.exe", built / "DDRAW.dll"
    if not runner.is_file() or not shim.is_file():
        sys.exit("build first: uv run --no-project python -I tools/build.py")
    scenario = o.scenario.resolve()
    if not scenario.is_file():
        sys.exit(f"no scenario {o.scenario}")
    copy = REPO / ".local/oracle/game"
    prepare(game, copy, shim)

    # A folder per run: pictures of the original are never overwritten.
    out = REPO / f".local/oracle/runs/{name}-{time.strftime('%m%d-%H%M%S')}"
    out.mkdir(parents=True, exist_ok=True)
    env = {**os.environ, "ORACLE_OUT": str(out), "ORACLE_SCENARIO": str(scenario),
           "ORACLE_CLOCK": "real" if o.real_clock else "virtual", "ORACLE_FPS": str(o.fps), "ORACLE_RATE": str(o.rate)}
    with open(out / "runner.log", "wb") as log, subprocess.Popen([runner, copy, str(o.seconds)], env=env,
                                                                stdout=subprocess.PIPE) as run:
        for line in run.stdout:
            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()
            log.write(line)
    print(f"pictures and logs: {out} (exit {run.returncode})")
    sys.exit(run.returncode)


if __name__ == "__main__":
    main()

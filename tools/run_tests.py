"""Runs roborumble_test with one process per case, several at once, and writes the test-results.json of a full run.

    uv run --no-project python -I tools/run_tests.py [filter] [--game <folder>] [--jobs n] [--exe <test program>]
                                                     [--one-process]

The test program runs its cases one after the other (anvil src/test_main.cpp); this script starts it once per case
with the exact filter "=name" and keeps --jobs of them running, the longest first by the times of the last run
(.local/bin/test-times.json). The cases write fixed names beside the program and below its test-temp, and start
roborumble.exe, the launcher and the setup from there, so every slot has its own folder .local/bin/run/<slot> with
links to these programs. What a case writes there moves beside the program when it ends, so the pictures are in
.local/bin/*-shots as after a run in one process.
A failed case prints its whole output as soon as it ends. Without a filter the script writes .local/bin/test-results.json
as the program itself would (tools/progress.py --record). The filter means what it means to the program: a part of the
name, or "=name" for exactly one case. Exit code 1 when a case fails, crashes or nothing ran.
--one-process starts the program once for all cases, as before this script: slower, but it finds a case that depends
on what an earlier one left behind.
From re-silver tools/run_tests.py.
"""
from __future__ import annotations

import argparse
import contextlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from dataclasses import dataclass
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import machine
from machine import REPO

BIN = REPO / ".local/bin"
TIMES = BIN / "test-times.json"
RESULTS = BIN / "test-results.json"
EXE = "roborumble_test.exe" if machine.WINDOWS else "roborumble_test"
# What the cases start or read beside the test program (tests/support.cpp run_game, tests/test_installer.cpp).
BESIDE = ("roborumble.exe", "re-roborumble-launcher.exe", "re-roborumble-setup.exe", "OFL-Archivo.txt", "roborumble",
          "re-roborumble-launcher")
JOBS = 8
NO_WINDOW = 0x08000000 if machine.WINDOWS else 0  # CREATE_NO_WINDOW: no console window when started without one


@dataclass
class Outcome:
    case: str
    output: str
    code: int
    seconds: float

    def failures(self) -> int:
        """Failed checks as the program counts them; a run without its last line (crash, time limit) counts one."""
        found = re.search(r"^(?:BESTANDEN|FEHLGESCHLAGEN) \((\d+) Fehler", self.output, re.M)
        if not found:
            return 1
        return max(int(found[1]), 1 if self.code else 0)

    def skipped(self) -> bool:
        return re.search(rf"^== {re.escape(self.case)} \(übersprungen", self.output, re.M) is not None

    def progress(self) -> list[tuple[str, int, int]]:
        return [(k, int(a), int(b)) for k, a, b in re.findall(r"^\s+Fortschritt (\S+): (-?\d+) von (-?\d+)$",
                                                               self.output, re.M)]


def selected(name: str, filter_: str) -> bool:
    """As the test program chooses (anvil src/test_main.cpp, selected)."""
    return name == filter_[1:] if filter_.startswith("=") else filter_ in name


def longest_first(cases: list[str], last_times: dict[str, float]) -> list[str]:
    """A long case started last would run alone at the end. Unknown ones first: they may be long."""
    return sorted(cases, key=lambda case: last_times.get(case, float("inf")), reverse=True)


def results_json(cases: list[str], outcomes: list[Outcome]) -> str:
    """The text the test program writes after a run without a filter (anvil src/test_main.cpp, write_results)."""
    by_case = {o.case: o for o in outcomes}
    ran = [c for c in cases if c in by_case and not by_case[c].skipped()]
    skipped = [c for c in cases if c in by_case and by_case[c].skipped()]
    progress: dict[str, tuple[int, int]] = {}
    for case in cases:  # in the order of the program: a later case overwrites a key
        if case in by_case:
            for key, done, total in by_case[case].progress():
                progress[key] = (done, total)

    def items(rows: list[str]) -> str:
        return "".join(("," if i else "") + "\n    " + row for i, row in enumerate(rows))

    def quoted(text: str) -> str:  # as json_escape there: backslash and quote escaped, control characters left out
        return '"' + "".join("\\" + c if c in '"\\' else c for c in text if ord(c) >= 0x20) + '"'

    return (f'{{\n  "failures": {sum(o.failures() for o in outcomes)},\n  "cases": {{'
            + items([f"{quoted(c)}: {'false' if by_case[c].failures() else 'true'}" for c in ran])
            + '\n  },\n  "skipped": [' + items([quoted(c) for c in skipped])
            + '\n  ],\n  "progress": {' + items([f"{quoted(k)}: [{v[0]}, {v[1]}]" for k, v in sorted(progress.items())])
            + "\n  }\n}\n")


def place(source: Path, target: Path) -> None:
    """The file of the build in a slot: a hard link, which follows the next build by itself, else a copy."""
    if target.exists():
        if os.path.samefile(source, target):
            return
        stat, own = source.stat(), target.stat()
        if (own.st_size, own.st_mtime) == (stat.st_size, stat.st_mtime):
            return
        target.unlink()
    try:
        os.link(source, target)
    except OSError:
        shutil.copy2(source, target)


def slot_programs(exe: Path, count: int) -> list[Path]:
    """The test program and what it starts, once per slot."""
    programs = []
    for i in range(count):
        folder = exe.parent / "run" / str(i)
        folder.mkdir(parents=True, exist_ok=True)
        for name in (exe.name, *BESIDE):
            if (exe.parent / name).is_file():
                place(exe.parent / name, folder / name)
        programs.append(folder / exe.name)
    return programs


def gather(program: Path, home: Path) -> None:
    """Moves what a case wrote into its slot to the same place beside the test program, where docs/oracle.md,
    docs/slice.md and tools/shots.py look for the pictures. Left behind in the slot they would go stale unseen."""
    slot = program.parent
    for entry in slot.iterdir():
        if entry.name in (program.name, "test-temp", *BESIDE):
            continue
        inside = list(entry.rglob("*")) if entry.is_dir() else []
        for file in [entry] if entry.is_file() else [f for f in inside if f.is_file()]:
            target = home / file.relative_to(slot)
            target.parent.mkdir(parents=True, exist_ok=True)
            with contextlib.suppress(OSError):  # still open in a program the case left running: it stays
                os.replace(file, target)
        # Deepest first; a folder that still holds a file stays.
        for folder in sorted((f for f in [entry, *inside] if f.is_dir()), key=lambda f: len(f.parts), reverse=True):
            with contextlib.suppress(OSError):
                folder.rmdir()


def gather_leftovers(exe: Path) -> None:
    """What an aborted run left in any slot, also in one this run does not use: a later run on that slot would move
    it over a fresh picture."""
    for slot in (exe.parent / "run").glob("*"):
        if slot.is_dir():
            gather(slot / exe.name, exe.parent)


def run(exe: Path, game: str, filter_: str, jobs: int) -> int:
    listed = subprocess.run([str(exe), "--list"], capture_output=True, encoding="utf-8", errors="replace")
    if listed.returncode:
        sys.exit(f"{exe} --list failed (exit {listed.returncode})")
    cases = [c for c in listed.stdout.splitlines() if c and selected(c, filter_)]
    if not cases:
        print(f"FAIL no case matches '{filter_}'")
        return 1
    times_file, results_file = exe.parent / TIMES.name, exe.parent / RESULTS.name
    last_times = json.loads(times_file.read_text(encoding="utf-8")) if times_file.is_file() else {}
    todo = longest_first(cases, last_times)
    if not filter_:
        results_file.unlink(missing_ok=True)  # after a crash no old state may be recorded
    gather_leftovers(exe)
    free = slot_programs(exe, min(jobs, len(todo)))
    env ={**os.environ, "ROBORUMBLE_BACKGROUND": "1"}
    print(f"{len(cases)} cases, {len(free)} at once", flush=True)
    begin = time.monotonic()
    outcomes: list[Outcome] = []

    def one(case: str, program: Path) -> Outcome:
        start = time.monotonic()
        done = subprocess.run([str(program), game, "=" + case], env=env, cwd=program.parent, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, encoding="utf-8", errors="replace", creationflags=NO_WINDOW)
        return Outcome(case, done.stdout, done.returncode, time.monotonic() - start)

    with ThreadPoolExecutor(len(free)) as pool:
        running = {}
        while todo or running:
            while todo and free:
                program = free.pop()
                running[pool.submit(one, todo.pop(0), program)] = program
            finished, _ = wait(running, return_when=FIRST_COMPLETED)
            for future in finished:
                program = running.pop(future)
                gather(program, exe.parent)
                free.append(program)
                o = future.result()
                outcomes.append(o)
                state = "übersprungen" if o.skipped() else "FAIL" if o.failures() else "ok"
                print(f"{time.monotonic() - begin:6.1f} s  {state:<4} {o.case} ({o.seconds:.1f} s)", flush=True)
                if o.failures():  # the whole output of a failed case at once, not at the end
                    print(o.output.rstrip() + f"\n     exit {o.code}\n", flush=True)

    times_file.write_text(json.dumps({**last_times, **{o.case: round(o.seconds, 1) for o in outcomes}}, indent=1,
                                     sort_keys=True) + "\n", encoding="utf-8")
    if not filter_:
        results_file.write_text(results_json(cases, outcomes), encoding="utf-8")
        print(f"Results: {results_file}")
    failures = sum(o.failures() for o in outcomes)
    skipped = sum(o.skipped() for o in outcomes)
    print("Slowest cases:")
    for o in sorted(outcomes, key=lambda o: o.seconds, reverse=True)[:10]:
        print(f"{o.seconds:9.1f} s  {o.case}")
    for o in outcomes:
        if o.failures():
            print(f"FAIL {o.case}")
    print(f"{'FEHLGESCHLAGEN' if failures else 'BESTANDEN'} ({failures} Fehler, {skipped} übersprungen, "
          f"{len(outcomes) - skipped} gelaufen) in {time.monotonic() - begin:.0f} s")
    return 1 if failures else 0


def one_process(exe: Path, game: str, filter_: str) -> int:
    """The program as it is, its cases in the order they are registered: only this finds a case that fails after
    another one, for example on a cache or a global that the earlier case leaves behind."""
    gather_leftovers(exe)
    # With a handle given, the others are those of this script too; without one the output went to the hidden console.
    return subprocess.run([str(exe), game, filter_], env={**os.environ, "ROBORUMBLE_BACKGROUND": "1"}, cwd=exe.parent,
                          stdin=subprocess.DEVNULL, creationflags=NO_WINDOW).returncode


def game_folder() -> Path:
    """As tools/build.py: a work tree without game data takes that of the main one."""
    own = REPO / ".local/game"
    return own if own.exists() else machine.main_worktree() / ".local/game"


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("filter", nargs="?", default="")
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--jobs", type=int, default=min(JOBS, os.cpu_count() or 1))
    p.add_argument("--exe", type=Path, default=BIN / EXE)
    p.add_argument("--one-process", action="store_true", help="all cases in one process, one after the other")
    o = p.parse_args(argv)
    exe, game = o.exe.resolve(), str((o.game or game_folder()).resolve())
    if o.one_process:
        return one_process(exe, game, o.filter)
    return run(exe, game, o.filter, max(1, o.jobs))


if __name__ == "__main__":
    sys.exit(main())

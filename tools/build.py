"""Builds roborumble.exe, re-roborumble-launcher.exe, re-roborumble-setup.exe and roborumble_test.exe into .local/bin
and runs the test, one process per case and several at once (tools/run_tests.py), or with --one-process all cases in
one process as the program runs them: slower, but only that finds a case that fails after another one.

    uv run --no-project python -I tools/build.py [--no-test] [--version X.Y.Z] [--game <folder>] [--jobs n | --one-process]
                                                 [--build-timeout 900] [--test-timeout 7200]

Windows: Release, Win32, v141_xp. Needs Visual Studio 2022 with "MSVC v141 x86/x64 (14.16)" and "C++ Windows XP Support
for VS 2017 (v141)".
macOS: tools/build-mac.sh (--game and the time limits are Windows only, the game data comes from ROBORUMBLE_GAME_DIR).
"""
from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_names
import machine
from machine import REPO, run

BUILT = ("app/Release/roborumble.exe", "launcher/Release/re-roborumble-launcher.exe", "tests/Release/roborumble_test.exe",
         "setup/Release/re-roborumble-setup.exe")


def limited(what: str, seconds: float, *command: str | Path) -> None:
    """Runs a command with an outer time limit: the whole process tree ends with it."""
    process = subprocess.Popen([str(part) for part in command], cwd=REPO)
    try:
        code = process.wait(seconds)
    except subprocess.TimeoutExpired:
        sys.exit(f"{what} stopped after {seconds} s")
    finally:
        if process.poll() is None:
            subprocess.run(["taskkill", "/t", "/f", "/pid", str(process.pid)], capture_output=True)
            process.wait()
    if code:
        sys.exit(f"{what} failed with exit code {code}")


def main(argv: list[str] | None = None) -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--no-test", action="store_true")
    p.add_argument("--version", help="override the version derived from Git on Windows")
    p.add_argument("--game", type=Path, metavar="FOLDER")
    p.add_argument("--build-timeout", type=int, default=900, metavar="SECONDS")
    p.add_argument("--jobs", type=int, help="cases at once (default as tools/run_tests.py: 8, at most the cores)")
    p.add_argument("--one-process", action="store_true", help="all cases in one process, one after the other")
    p.add_argument("--test-timeout", type=int, default=7200, metavar="SECONDS")
    o = p.parse_args(argv)
    if not machine.WINDOWS:
        if sys.platform != "darwin":
            sys.exit("tools/build.py builds on Windows and macOS only")
        if o.version is not None:
            p.error("--version is supported on Windows only")
        check_names.main()
        run("sh", "tools/build-mac.sh", *([] if o.no_test else ["-t"]))
        return
    import ctypes
    kernel = ctypes.windll.kernel32
    kernel.GetCurrentProcess.restype = ctypes.c_void_p
    kernel.SetPriorityClass(ctypes.c_void_p(kernel.GetCurrentProcess()), 0x4000)  # below normal, children inherit it

    # A worktree has no game data of its own: take that of the main work tree.
    game = o.game.resolve() if o.game else REPO / ".local/game"
    if not o.game and not game.exists():
        game = machine.main_worktree() / ".local/game"
    build, bin_ = REPO / ".local/build", REPO / ".local/bin"

    check_names.main()
    if o.version is not None or not (build / "CMakeCache.txt").is_file():
        version = [] if o.version is None else [f"-DROBORUMBLE_VERSION={o.version}"]
        run("cmake", "-S", REPO, "-B", build, "-G", "Visual Studio 17 2022", "-A", "Win32", "-T", "v141_xp",
            *version, failure="CMake configuration failed")
    with machine.build_slot():
        limited("Build", o.build_timeout, "cmake", "--build", build, "--config", "Release", "-j", "4", "--",
                "/nologo", "/v:minimal", "/nr:false", "/p:XPDeprecationWarning=false")

    bin_.mkdir(parents=True, exist_ok=True)
    # The license of the fonts inside the launcher goes with it.
    shutil.copy2(build / "_deps/anvil-src/third_party/archivo/OFL.txt", bin_ / "OFL-Archivo.txt")
    for exe in BUILT:
        try:
            shutil.copy2(build / exe, bin_)
        except PermissionError:
            sys.exit(f"{Path(exe).name} is running and locked: close it, then build again")
    print(f"built: {', '.join(str(bin_ / Path(exe).name) for exe in BUILT)}")
    # Next to the game data, where it starts without switches.
    if game.exists():
        for exe in ("roborumble.exe", "re-roborumble-launcher.exe"):
            try:
                shutil.copy2(bin_ / exe, game)
            except PermissionError:
                print(f"warning: {exe} in the game folder is running and was not replaced")

    if not o.no_test:
        limited("roborumble_test", o.test_timeout, sys.executable, "-I", REPO / "tools/run_tests.py", "--game", game,
                *(["--jobs", str(o.jobs)] if o.jobs else []), *(["--one-process"] if o.one_process else []))


if __name__ == "__main__":
    main()

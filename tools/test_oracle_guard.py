"""uv run --no-project python -I tools/test_oracle_guard.py   (after tools/build.ps1)

Proves that the guard of the oracle stops a program that opens a window or an audio driver.
"""

import os
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

root = Path(__file__).resolve().parent.parent
built = root / ".local" / "build" / "tools" / "oracle" / "Release"

with tempfile.TemporaryDirectory(dir=root / ".local") as folder:
    shutil.copy(built / "oracle_probe.exe", Path(folder, "rr_soft.exe"))
    Path(folder, "DDRAW.dll").write_bytes(b"")
    for mode, code, words in (
        ("idle", 0, "violation=0"),
        ("window", 1, "window on the visible desktop"),
        ("sound", 1, "module loaded"),
    ):
        started = time.monotonic()
        # On a loaded machine a start can take more than 80 s. The runner ends the probe at its own limit; the limit
        # here is longer, and the job object of the runner takes the probe with it.
        run = subprocess.run(
            [built / "oracle_runner.exe", folder, "300"],
            env={**os.environ, "ORACLE_PROBE": mode},
            capture_output=True,
            text=True,
            timeout=330,
        )
        print(f"{mode}: exit code {run.returncode} after {time.monotonic() - started:.1f} s")
        assert run.returncode == code and words in run.stdout, (mode, run.returncode, run.stdout)
print("ok")

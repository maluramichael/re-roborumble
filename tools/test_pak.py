"""uv run --no-project python -I tools/test_pak.py [game PAK folder]"""

import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import pak  # noqa: E402


def fails(call):
    try:
        call()
    except ValueError:
        return True
    return False


body = b"\x07a\\b.txt" + struct.pack("<I", 2) + b"hi"
good = b"VFSD" + struct.pack("<I", 1) + body + b"DSFV"
assert list(pak.entries(good)) == [("a\\b.txt", b"hi")]
assert fails(lambda: list(pak.entries(good[:-1])))
assert fails(lambda: list(pak.entries(good + b"x")))
assert fails(lambda: list(pak.entries(b"VFSD" + struct.pack("<I", 2) + body + b"DSFV")))
assert fails(lambda: pak.target("out", "..\\evil"))
assert fails(lambda: pak.target("out", "C:\\evil"))

if len(sys.argv) > 1:
    for archive in pak.archives(sys.argv[1]):
        print(archive.name, sum(1 for _ in pak.entries(archive.read_bytes())))
print("ok")

"""uv run --no-project python -I tools/test_formats.py"""

import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import formats  # noqa: E402


def fails(call):
    try:
        call()
    except ValueError:
        return True
    return False


def chunk(pos, kind, body):
    return struct.pack("<II", kind, pos + 8 + len(body)) + body


head = b"BMSH" + struct.pack("<H", 1) + b"\x01m\x01t"
faces = struct.pack("<I", 1) + struct.pack("<4HII", 0, 1, 2, 0, 32, 0)
obj = chunk(len(head), 1, b"\x01o" + struct.pack("<I", 3) + bytes(60) + faces)
model = head + obj + chunk(len(head + obj), 3, b"\x00" + struct.pack("<3f", 1, 2, 3))
materials, objects = formats.mesh(model)
assert materials == [("m", "t")] and objects[0]["name"] == "o" and objects[0]["point"] == (1, 2, 3)
assert fails(lambda: formats.mesh(model[:-1]))
assert fails(lambda: formats.mesh(model.replace(struct.pack("<4H", 0, 1, 2, 0), struct.pack("<4H", 0, 1, 3, 0))))

anim = b"BMSA" + struct.pack("<II", 1, 1) + b"\x01o" + struct.pack("<H12f", 0, *range(12))
assert formats.animation(anim) == (["o"], [[tuple(map(float, range(12)))]])
assert fails(lambda: formats.animation(anim[:-1]))

field = struct.pack("<II", 2, 1) + bytes(18)
assert formats.battlefield(field)[:2] == (2, 1)
assert fails(lambda: formats.battlefield(field + b"x"))
print("ok")

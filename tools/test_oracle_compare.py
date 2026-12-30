"""uv run --no-project python -I tools/test_oracle_compare.py"""

import struct
import sys
import tempfile
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import oracle_compare as oc  # noqa: E402


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


def png(path, pixels, width=20):
    rows = b"".join(b"\0" + bytes(c for p in pixels[y : y + width] for c in p) for y in range(0, len(pixels), width))
    head = struct.pack(">IIBBBBB", width, len(pixels) // width, 8, 2, 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


black = [(0, 0, 0)] * 200
# 24 apart is still the same pixel, 25 is not; 2 of 200 pixels are exactly the 1 % that passes.
near = [(24, 0, 0)] * 200
two = [(25, 0, 0)] * 2 + black[2:]
three = [(25, 0, 0)] * 3 + black[3:]

with tempfile.TemporaryDirectory(dir=Path(__file__).resolve().parent.parent) as folder:
    a, b, masks = Path(folder, "a"), Path(folder, "b"), Path(folder, "masks.txt")
    a.mkdir()
    b.mkdir()
    masks.write_text("# nothing\nshot 0 0 3 1  # the three pixels\n", encoding="utf-8")
    none = Path(folder, "none.txt")
    none.write_text("", encoding="utf-8")
    png(a / "shot.png", black)
    for pixels, expected in ((near, 0), (two, 0), (three, 1)):
        png(b / "shot.png", pixels)
        assert oc.main([str(a), str(b), "--masks", str(none)]) == expected, expected
    assert oc.main([str(a), str(b), "--masks", str(masks)]) == 0
    (b / "shot.png").unlink()
    assert oc.main([str(a), str(b), "--masks", str(none)]) == 1
    assert oc.main([str(b), str(a), "--masks", str(none)]) == 1  # an empty reference proves nothing
# the line filters re::write_png picks: one row of each kind gives back the pixels
filtered = bytes([1, 1, 2, 3, 3, 3, 3,  2, 1, 1, 1, 1, 1, 1,  3, 1, 1, 1, 1, 1, 1,  4, 1, 1, 1, 1, 1, 1,  0, 9, 9, 9, 9, 9, 9])
assert oc.unfilter("x", filtered, 7) == bytes([1, 2, 3, 4, 5, 6,  2, 3, 4, 5, 6, 7,  2, 2, 3, 4, 5, 6,  3, 3, 4, 5, 6, 7,  9, 9, 9, 9, 9, 9])
print("ok")

"""The icon the launcher embeds (icon.png), out of app/roborumble.ico. Run after a change of the icon:

    uv run --no-project python -I launcher/art/render.py

title.png, lettering.png and spine.png are composed from the game's own art, their raw material stays in .local/.
"""
from __future__ import annotations

import struct
import zlib
from pathlib import Path

ART = Path(__file__).resolve().parent


def icon_png(ico: bytes) -> bytes:
    """The 256 px picture of the icon: a BMP entry (header, then BGRA rows from the bottom up)."""
    entries = (6 + 16 * i for i in range(struct.unpack_from("<H", ico, 4)[0]))
    entry = next(e for e in entries if ico[e] == 0)  # width 0 means 256
    start = struct.unpack_from("<I", ico, entry + 12)[0] + 40
    rows = bytearray()
    for y in range(255, -1, -1):
        row = ico[start + y * 1024:start + y * 1024 + 1024]
        rgba = bytearray(row)
        rgba[0::4], rgba[2::4] = row[2::4], row[0::4]
        rows += b"\x00" + rgba

    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 256, 256, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


if __name__ == "__main__":
    (ART / "icon.png").write_bytes(icon_png((ART.parent.parent / "app/roborumble.ico").read_bytes()))

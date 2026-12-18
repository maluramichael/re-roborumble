"""Draw a map from above out of the game data: ground textures per cell, placed objects as red squares.

uv run --no-project python -I tools/render_map.py <extracted folder> <map, e.g. a-01> <out.png>

It is a reading check for the formats, not the game's renderer.
"""

import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import formats  # noqa: E402

TILE = 16


def texture(data):
    """Largest level of a 3dfx "yiq" .3df as (width, height, [(r, g, b)]).

    After four text lines: 16 luma values, then 4 I and 4 Q colour triples (signed, big endian), then one byte
    per texel: 4 bits luma, 2 bits I, 2 bits Q.
    """
    head = data.split(b"\n", 4)
    if head[1] != b"yiq":
        return None
    size = int(head[2].split()[-1])
    a, b = (int(x) for x in head[3].split()[-2:])
    width, height = size // max(1, b // a), size // max(1, a // b)
    table = struct.unpack_from(">40h", head[4])
    luma, i, q = table[:16], table[16:28], table[28:40]
    colours = [tuple(max(0, min(255, luma[n >> 4] + i[(n >> 2 & 3) * 3 + c] + q[(n & 3) * 3 + c])) for c in range(3))
               for n in range(256)]
    return width, height, [colours[n] for n in head[4][80:80 + width * height]]


def png(path, width, height, pixels):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    rows = b"".join(b"\x00" + bytes(v for p in pixels[y * width:(y + 1) * width] for v in p) for y in range(height))
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def render(root, name):
    folder = Path(root) / "maps" / name
    width, height, cells = formats.battlefield((folder / f"{name}.bf").read_bytes())
    textures = []
    for entry in formats.lines(folder / f"{name}.dct"):
        path = Path(root) / "bkg" / f"{entry.lower()}.3df"
        textures.append(texture(path.read_bytes()) if path.exists() else None)
    pixels = [(255, 0, 255)] * (width * height * TILE * TILE)  # magenta: texture not readable
    for index, cell in enumerate(cells):
        found = textures[int.from_bytes(cell[:2], "little")]
        if not found:
            continue
        tw, th, texels = found
        left, top = index % width * TILE, index // width * TILE
        for y in range(TILE):
            for x in range(TILE):
                pixels[(top + y) * width * TILE + left + x] = texels[y * th // TILE * tw + x * tw // TILE]
    for line in formats.lines(folder / f"{name}.map"):
        x, y = (int(v) for v in line.split(",")[1:3])
        if 0 <= x < width and 0 <= y < height:
            for d in range(4, TILE - 4):
                for e in range(4, TILE - 4):
                    pixels[(y * TILE + d) * width * TILE + x * TILE + e] = (220, 40, 40)
    return width * TILE, height * TILE, pixels


if __name__ == "__main__":
    formats.limit(1.5, 4)
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)
    png(sys.argv[3], *render(sys.argv[1], sys.argv[2]))

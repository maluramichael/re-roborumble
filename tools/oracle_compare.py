"""uv run --no-project python -I tools/oracle_compare.py <reference> <candidate> [--masks tools/oracle/masks.txt]

Compares two pictures, or all pictures of two run folders by name. Exit 1 when a picture is missing or more
than 1 % of its pixels differ (a channel more than 24 apart) outside the masks. Reads the PNGs that
rr::write_png writes (8 bit RGB, no line filter).
"""

import struct
import sys
import zlib
from pathlib import Path

CHANNEL = 24
SHARE = 0.01


def read_png(path):
    data = Path(path).read_bytes()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a PNG")
    at, size, packed = 8, None, b""
    while at + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[at : at + 8])
        body = data[at + 8 : at + 8 + length]
        at += 12 + length
        if kind == b"IHDR":
            width, height, depth, colour = struct.unpack(">IIBB", body[:10])
            if (depth, colour, body[12]) != (8, 2, 0):
                raise ValueError(f"{path}: only 8 bit RGB without interlace")
            size = (width, height)
        elif kind == b"IDAT":
            packed += body
    if size is None:
        raise ValueError(f"{path}: no header")
    raw = zlib.decompress(packed)
    row = size[0] * 3 + 1
    if len(raw) != row * size[1] or any(raw[y * row] for y in range(size[1])):
        raise ValueError(f"{path}: line filters are not supported")
    return size, b"".join(raw[y * row + 1 : (y + 1) * row] for y in range(size[1]))


def read_masks(path):
    """Lines "name x y width height  # why"; name is the picture without .png, * stands for every picture."""
    masks = []
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        words = line.split("#")[0].split()
        if words:
            name, *box = words
            x, y, width, height = map(int, box)
            masks.append((name, x, y, width, height))
    return masks


def difference(reference, candidate, masks=()):
    """(share of differing pixels, mean channel distance), both over the unmasked pixels."""
    (size, a), (other, b) = reference, candidate
    if size != other:
        return 1.0, 255.0
    width, height = size
    masked = set()
    for x, y, w, h in masks:
        for row in range(max(y, 0), min(y + h, height)):
            masked.update(range(row * width + max(x, 0), row * width + min(x + w, width)))
    differing = total = 0
    for pixel in range(width * height):
        if pixel in masked:
            continue
        at = pixel * 3
        distance = [abs(a[at + c] - b[at + c]) for c in range(3)]
        differing += max(distance) > CHANNEL
        total += sum(distance)
    counted = width * height - len(masked)
    return (differing / counted, total / (3 * counted)) if counted else (0.0, 0.0)


def main(args):
    masks = []
    if "--masks" in args:
        at = args.index("--masks")
        masks = read_masks(args[at + 1])
        args = args[:at] + args[at + 2 :]
    else:
        masks = read_masks(Path(__file__).resolve().parent / "oracle" / "masks.txt")
    reference, candidate = map(Path, args)
    pairs = [(reference, candidate)]
    if reference.is_dir():
        pairs = [(picture, candidate / picture.name) for picture in sorted(reference.glob("*.png"))]
    failed = not pairs
    for left, right in pairs:
        if not right.is_file():
            print(f"{left.stem}: missing in {right.parent}")
            failed = True
            continue
        boxes = [mask[1:] for mask in masks if mask[0] in ("*", left.stem)]
        share, mean = difference(read_png(left), read_png(right), boxes)
        bad = share > SHARE
        failed |= bad
        print(f"{left.stem}: {share:.3%} differ, mean {mean:.2f}{'  FAIL' if bad else ''}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

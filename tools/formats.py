"""Readers for the Robo Rumble models and maps, and a check over every extracted file.

uv run --no-project python -I tools/formats.py <folder written by pak.py extract>
"""

import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from guard import limit  # noqa: E402

# Files the original ships broken or in another layout. Anything else that does not parse is an error.
EXPECTED_BAD = {"elements/metal.msa"}
CELL = 9  # bytes per battlefield cell


def _need(ok, what):
    if not ok:
        raise ValueError(what)


def _name(data, pos):
    _need(pos < len(data) and pos + 1 + data[pos] <= len(data), "name beyond end of file")
    return data[pos + 1:pos + 1 + data[pos]].decode("cp1252"), pos + 1 + data[pos]


def _u32(data, pos):
    _need(pos + 4 <= len(data), "file ends early")
    return struct.unpack_from("<I", data, pos)[0]


def mesh(data):
    """Binary "BMSH": u16 material count, (material, texture) names, then chunks u32 type, u32 end offset.

    Type 1 is an object (name, vertices x y z u v, faces), 2 a 3x3 matrix, 3 a point, both after a name.
    """
    _need(data[:4] == b"BMSH" and len(data) >= 6, "no BMSH header")
    pos, materials, objects = 6, [], []
    for _ in range(struct.unpack_from("<H", data, 4)[0]):
        material, pos = _name(data, pos)
        texture, pos = _name(data, pos)
        materials.append((material, texture))
    while pos < len(data):
        kind, end = _u32(data, pos), _u32(data, pos + 4)
        _need(pos + 8 < end <= len(data), f"bad chunk end at {pos:#x}")
        name, body = _name(data[:end], pos + 8)
        if kind == 1:
            count = _u32(data[:end], body)
            body += 4
            _need(body + count * 20 <= end, "vertices beyond chunk")
            vertices = [struct.unpack_from("<5f", data, body + i * 20) for i in range(count)]
            body += count * 20
            count = _u32(data[:end], body)
            body += 4
            _need(body + count * 16 == end, "faces do not fill the chunk")
            faces = [struct.unpack_from("<4HII", data, body + i * 16) for i in range(count)]
            _need(all(max(f[:3]) < len(vertices) for f in faces), "face index out of range")
            objects.append({"name": name, "vertices": vertices, "faces": faces})
        else:
            _need(kind in (2, 3) and end - body == (36 if kind == 2 else 12), f"unknown chunk {kind}")
            _need(objects, "chunk before the first object")
            objects[-1]["matrix" if kind == 2 else "point"] = struct.unpack_from(f"<{(end - body) // 4}f", data, body)
        pos = end
    return materials, objects


def animation(data):
    """"BMSA": u32 frames, u32 objects, names, then frames x objects records of u16 index and a 3x4 matrix."""
    _need(data[:4] == b"BMSA", "no BMSA header")
    frames, count = _u32(data, 4), _u32(data, 8)
    pos, names = 12, []
    for _ in range(count):
        name, pos = _name(data, pos)
        names.append(name)
    _need(pos + frames * count * 50 == len(data), "record size does not match")
    records = [struct.unpack_from("<H12f", data, pos + i * 50) for i in range(frames * count)]
    _need(all(r[0] == i % count for i, r in enumerate(records)), "record order")
    return names, [[r[1:] for r in records[f * count:(f + 1) * count]] for f in range(frames)]


def battlefield(data):
    """u32 width, u32 height, then 9 bytes per cell. Bytes 0-1 index the .dct texture list."""
    width, height = _u32(data, 0), _u32(data, 4)
    _need(len(data) == 8 + width * height * CELL, "size does not match")
    return width, height, [data[8 + i * CELL:8 + (i + 1) * CELL] for i in range(width * height)]


def lines(path):
    return [line.strip() for line in path.read_text("cp1252").splitlines() if line.strip()]


def check(root):
    """Parse every model and map below root. Returns (counts, problems)."""
    root = Path(root)
    counts = {"mesh": 0, "text mesh": 0, "animation": 0, "map": 0, "placed object": 0}
    problems, failed = [], set()
    for path in sorted(root.rglob("*")):
        suffix = path.suffix.lower()
        if suffix not in (".msh", ".msa"):
            continue
        data = path.read_bytes()
        try:
            if suffix == ".msa":
                animation(data)
                counts["animation"] += 1
            elif data[:4] == b"BMSH":
                mesh(data)
                counts["mesh"] += 1
            else:
                counts["text mesh"] += 1
        except ValueError as error:
            name = path.relative_to(root).as_posix().lower()
            failed.add(name)
            if name not in EXPECTED_BAD:
                problems.append(f"{name}: {error}")
    classes = {line.split(",")[0].lower() for line in lines(root / "obstcls.dat")}
    for field in sorted(root.glob("maps/*/*.bf")):
        textures = lines(field.with_suffix(".dct"))
        try:
            _, _, cells = battlefield(field.read_bytes())
            _need(all(int.from_bytes(c[:2], "little") < len(textures) for c in cells), "texture index out of range")
            counts["map"] += 1
        except ValueError as error:
            problems.append(f"{field.name}: {error}")
        for line in lines(field.with_suffix(".map")):
            counts["placed object"] += 1
            if line.split(",")[0].lower() not in classes:
                problems.append(f"{field.stem}.map: unknown object {line}")
    problems += [f"{name}: listed as broken but parses or is missing" for name in sorted(EXPECTED_BAD - failed)]
    return counts, problems


if __name__ == "__main__":
    limit(1.5, 4)
    if len(sys.argv) != 2:
        raise SystemExit(__doc__)
    counts, problems = check(sys.argv[1])
    for problem in problems:
        print(problem)
    print(", ".join(f"{v} {k}" for k, v in counts.items()), f"- {len(problems)} problems")
    sys.exit(1 if problems else 0)

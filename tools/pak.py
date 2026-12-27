"""Read Robo Rumble PAK archives: "VFSD", u32 count, then per entry u8 name length, name, u32 size, data, and "DSFV" at the end.

uv run --no-project python -I tools/pak.py list <pak or folder>
uv run --no-project python -I tools/pak.py extract <pak or folder> <out folder>
"""

import struct
import sys
from pathlib import Path, PureWindowsPath

sys.path.insert(0, str(Path(__file__).resolve().parent))
from guard import limit  # noqa: E402


def entries(data):
    """Yield (name, bytes). Raises ValueError unless the entries fill the archive exactly."""
    if data[:4] != b"VFSD":
        raise ValueError("no VFSD header")
    count, = struct.unpack_from("<I", data, 4)
    pos = 8
    for _ in range(count):
        if pos >= len(data) or pos + 1 + data[pos] + 4 > len(data):
            raise ValueError("archive ends early")
        name = data[pos + 1:pos + 1 + data[pos]].decode("cp1252")
        pos += 1 + data[pos]
        size, = struct.unpack_from("<I", data, pos)
        pos += 4
        if pos + size > len(data):
            raise ValueError(f"{name}: data beyond end of file")
        yield name, data[pos:pos + size]
        pos += size
    if data[pos:] != b"DSFV":
        raise ValueError(f"{len(data) - pos} bytes after the last entry, expected the DSFV footer")


def archives(source):
    source = Path(source)
    return sorted(source.glob("*.PAK")) if source.is_dir() else [source]


def target(out, name):
    """Where an entry goes below out. Names come from the file, so they must not leave it."""
    out = Path(out).resolve()
    path = (out / name.replace("\\", "/")).resolve()
    if PureWindowsPath(name).anchor or not path.is_relative_to(out):  # C: is a plain folder name outside Windows
        raise ValueError(f"{name!r} leaves the output folder")
    return path


def main(command, source, out=None):
    for archive in archives(source):
        for name, data in entries(archive.read_bytes()):
            if command == "list":
                print(f"{archive.name}\t{len(data)}\t{name}")
            else:
                path = target(out, name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)


if __name__ == "__main__":
    limit(1.5, 4)
    if len(sys.argv) < 3 or sys.argv[1] not in ("list", "extract") or (sys.argv[1] == "extract" and len(sys.argv) < 4):
        raise SystemExit(__doc__)
    main(*sys.argv[1:4])

"""Takes the gallery pictures of the README again and writes the gallery.

    uv run --no-project --with pillow python -I tools/shots.py [--only a,b] [--copy <folder>]
                                 needs the game data (--game <folder>) and the build (tools/build.ps1) before
    uv run --no-project python -I tools/shots.py --check        gallery fits docs/images/shots.txt, all pictures there
    uv run --no-project python -I tools/shots.py --readme       writes only the gallery, takes no pictures

From re-playbook/templates/tools/shots.py (handbook 21). Instead of starting the game once per picture, one run of the
test program draws all scenes (tests/test_gallery.cpp): in the background, no window, the software renderer.
docs/images/shots.txt has one line per picture:  name | caption
The gallery stands between <!-- gallery:start --> and <!-- gallery:end --> in the README, two columns.
"""
import argparse
import html
import os
import re
import subprocess
import sys
import time
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent

# Project
EXE = {"win32": ".local/bin/roborumble_test.exe", "darwin": ".local/bin-mac/roborumble_test"}
LIMIT_S = 300  # for all pictures
WIDTH = 1024  # of the JPEG files

IMAGES = REPO / "docs/images"
README = REPO / "README.md"
BLOCK = re.compile(r"<!-- gallery:start -->.*?<!-- gallery:end -->", re.S)


def read_list(text: str) -> list[tuple[str, str]]:
    shots = []
    for line in text.splitlines():
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        name, caption = (part.strip() for part in (line + "|").split("|")[:2])
        if not re.fullmatch(r"[a-z0-9-]+", name):
            raise SystemExit(f"shots.txt: name '{name}' may only have a-z, 0-9 and -")
        shots.append((name, caption))
    return shots


def gallery(shots) -> str:
    """HTML: a Markdown table always has a header row, GitHub shows it as an empty line above the pictures."""
    rows = ["<table>"]
    for i in range(0, len(shots), 2):
        rows.append("<tr>")
        for name, caption in shots[i:i + 2]:
            text = html.escape(caption, quote=True)
            rows.append(f'<td width="50%"><img src="docs/images/{name}.jpg" alt="{text}"><br>{text}</td>')
        rows.append("</tr>")
    return "\n".join([*rows, "</table>"])


def with_gallery(text: str, shots) -> str:
    block = f"<!-- gallery:start -->\n{gallery(shots)}\n<!-- gallery:end -->"
    if BLOCK.search(text):
        return BLOCK.sub(lambda _: block, text)
    return f"{text.rstrip()}\n\n## Screenshots\n\n{block}\n"


def write_readme(shots) -> None:
    README.write_bytes(with_gallery(README.read_text(encoding="utf-8"), shots).encode())


def check(shots) -> int:
    bad = [f"missing: docs/images/{name}.jpg" for name, _ in shots if not (IMAGES / f"{name}.jpg").is_file()]
    text = README.read_text(encoding="utf-8")
    if with_gallery(text, shots) != text:
        bad.append("the gallery in README.md does not fit docs/images/shots.txt: tools/shots.py --readme")
    print("\n".join(bad) if bad else f"gallery fits ({len(shots)} pictures)")
    return 1 if bad else 0


def game_folder() -> Path:
    # A worktree has no game data of its own: take that of the main work tree.
    if (REPO / ".local/game").exists():
        return REPO / ".local/game"
    git = subprocess.run(["git", "-C", str(REPO), "rev-parse", "--path-format=absolute", "--git-common-dir"],
                         capture_output=True, text=True, check=True)
    return Path(git.stdout.strip()).parent / ".local/game"


def take(shots, game: Path, copy: Path | None) -> list[str]:
    from PIL import Image
    if sys.platform not in EXE:
        raise SystemExit(f"no test program for {sys.platform} in EXE")
    exe = REPO / EXE[sys.platform]
    for path in (exe, game):
        if not path.exists():
            raise SystemExit(f"not there: {path}")
    stamp = time.strftime("%Y%m%d-%H%M%S")
    raw = REPO / ".local/shots" / stamp  # the raw pictures stay as evidence
    raw.mkdir(parents=True)
    env = {**os.environ, "ROBORUMBLE_BACKGROUND": "1", "ROBORUMBLE_GALLERY": str(raw)}
    try:
        code = subprocess.run([str(exe), str(game), "gallery_pictures"], env=env, timeout=LIMIT_S).returncode
    except subprocess.TimeoutExpired:
        raise SystemExit(f"the pictures were not done after {LIMIT_S} s")
    if code:
        raise SystemExit(f"roborumble_test failed with exit code {code}")
    failed = []
    for name, _ in shots:
        png = raw / f"{name}.png"
        if not png.is_file():
            print(f"{name}: no scene of that name in tests/test_gallery.cpp")
            failed.append(name)
            continue
        with Image.open(png) as source:
            size = (WIDTH, round(source.height * WIDTH / source.width))
            small = source.convert("RGB").resize(size, Image.LANCZOS)
        small.save(IMAGES / f"{name}.jpg", quality=88)
        if copy:
            copy.mkdir(parents=True, exist_ok=True)
            small.save(copy / f"{stamp}-{name}.jpg", quality=88)
        print(f"{name}: docs/images/{name}.jpg")
    return failed


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--readme", action="store_true")
    parser.add_argument("--only", default="")
    parser.add_argument("--copy", type=Path)
    parser.add_argument("--game", type=Path)
    options = parser.parse_args()
    shots = read_list((IMAGES / "shots.txt").read_text(encoding="utf-8"))
    if options.check:
        return check(shots)
    failed = []
    if not options.readme:
        only = [n for n in options.only.split(",") if n]
        unknown = set(only) - {name for name, _ in shots}
        if unknown:
            raise SystemExit(f"not in shots.txt: {', '.join(sorted(unknown))}")
        failed = take([s for s in shots if not only or s[0] in only], options.game or game_folder(), options.copy)
    write_readme(shots)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())

"""uv run --no-project python -I tools/test_tools.py      the logic of machine, build, check, check_names, check_recomp,
oracle, make_icon (with pillow) and launcher/art/render.py"""
from __future__ import annotations

import contextlib
import importlib.util
import io
import struct
import subprocess
import sys
import tempfile
import unittest
import zipfile
import zlib
from pathlib import Path
from unittest import mock

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS))
import build
import build_setup
import check
import check_names
import check_recomp
import machine
import oracle

try:
    import make_icon
except ImportError:  # no pillow
    make_icon = None

spec = importlib.util.spec_from_file_location("render", TOOLS.parent / "launcher/art/render.py")
render = importlib.util.module_from_spec(spec)
spec.loader.exec_module(render)

RECOMP = b'{"game": "g", "system": "s", "type": "port", "status": "playable"%s}'


class Check(unittest.TestCase):
    def test_steps(self):
        self.assertEqual(check.options([]).steps, ["format", "tidy", "xp", "asan", "affected", "linux"])
        self.assertEqual(check.options(["--full"]).steps, ["format", "tidy", "asan", "affected", "leak", "linux"])
        self.assertEqual(check.options(["--only", "format,tidy"]).steps, ["format", "tidy"])
        self.assertEqual(check.options(["--fix"]).steps, ["format"])
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            check.options(["--only", "test"])

    def test_leaks(self):
        self.assertEqual(check.leak_problem("x\nleaks: 0 bytes in 3 measurements\n"), "")
        self.assertIn("5 bytes", check.leak_problem("leaks: 5 bytes in 3 measurements\n"))
        self.assertIn("nothing", check.leak_problem("all tests passed\n"))

    def test_settings_are_lines_that_check_sh_can_read(self):
        text = (TOOLS / "check.py").read_text(encoding="utf-8")
        for name in ("FOLDERS", "EXTENSIONS", "TEST_EXE", "BACKGROUND_ENV", "DATA_ENV", "BUILD_TARGET", "TIDY_SKIP"):
            self.assertRegex(text, rf'(?m)^{name} = "', name)
        self.assertRegex(text, r"(?m)^TEST_ARGS = \[")


class Names(unittest.TestCase):
    def test_the_same_name_in_two_headers_stops(self):
        with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()) as out:
            (Path(folder) / "engine").mkdir()
            (Path(folder) / "engine/a.h").write_text("namespace rr {\nstruct Vertex {\n};\n}  // namespace rr\n")
            check_names.main(Path(folder))
            (Path(folder) / "engine/b.h").write_text("namespace rr {\nclass Vertex final {\n};\n}  // namespace rr\n")
            with self.assertRaisesRegex(SystemExit, "same type name"):
                check_names.main(Path(folder))
        self.assertIn("rr::Vertex: engine/a.h, engine/b.h", out.getvalue())


class Recomp(unittest.TestCase):
    def test_good_and_bad(self):
        self.assertEqual(check_recomp.problems(RECOMP % b""), [])
        for extra in (b', "version": 1', b', "notes": "needs the ISO"', b', "maintainers": [{"name": "n", "url": "u"}]'):
            self.assertEqual(len(check_recomp.problems(RECOMP % extra)), 1, extra)


class Build(unittest.TestCase):
    @unittest.skipUnless(machine.WINDOWS, "taskkill")
    def test_the_time_limit_and_the_exit_code_stop(self):
        build.limited("good", 60, sys.executable, "-c", "")
        with self.assertRaisesRegex(SystemExit, "bad failed with exit code 3"):
            build.limited("bad", 60, sys.executable, "-c", "raise SystemExit(3)")
        with self.assertRaisesRegex(SystemExit, "hung stopped after 1 s"):
            build.limited("hung", 1, sys.executable, "-c", "import time; time.sleep(60)")

    @unittest.skipUnless(all((build_setup.REPO / source).is_file() for source, _ in build_setup.PORTABLE), "no build")
    def test_the_portable_zip_holds_seven_files_in_one_folder(self):
        with zipfile.ZipFile(build_setup.portable("test")) as archive:
            names = archive.namelist()
        build_setup.REPO.joinpath(archive.filename).unlink()
        self.assertEqual(names, ["re-roborumble/" + name for name in (
            "roborumble.exe", "re-roborumble-launcher.exe", "LICENSE.txt", "NOTICE.txt", "THIRD_PARTY.txt",
            "OFL-Archivo.txt", "README.txt")])


class Oracle(unittest.TestCase):
    def test_settings_are_fresh_and_big_files_are_copied_once(self):
        with tempfile.TemporaryDirectory() as folder:
            game, copy, shim = Path(folder, "game"), Path(folder, "copy"), Path(folder, "shim.dll")
            (game / "PAK").mkdir(parents=True)
            for name in ("rr_soft.exe", "rrpak.lst", "PAK/BKG.PAK"):
                (game / name).write_text("first")
            shim.write_text("shim")
            oracle.prepare(game, copy, shim)
            (game / "PAK/BKG.PAK").write_text("second")
            (copy / "rrumble.ini").write_text("changed by the game")
            oracle.prepare(game, copy, shim)
            self.assertEqual((copy / "PAK/BKG.PAK").read_text(), "first")
            self.assertEqual((copy / "rrumble.ini").read_bytes(), (TOOLS / "oracle/rrumble.ini").read_bytes())
            self.assertEqual((copy / "DDRAW.dll").read_text(), "shim")

    def test_a_work_tree_takes_the_data_of_the_main_one(self):
        with tempfile.TemporaryDirectory() as folder, mock.patch.object(machine, "main_worktree",
                                                                       lambda repo: Path(folder, "main")):
            own = Path(folder, "tree/.local/game-gog/DATA")
            self.assertEqual(oracle.game_folder(Path(folder, "tree")), Path(folder, "main/.local/game-gog/DATA"))
            own.mkdir(parents=True)
            (own / "rr_soft.exe").touch()
            self.assertEqual(oracle.game_folder(Path(folder, "tree")), own)

    def test_scripts_start_as_documented(self):
        for script in ("build.py", "check.py", "oracle.py"):
            done = subprocess.run([sys.executable, "-I", TOOLS / script, "--help"], capture_output=True)
            self.assertEqual(done.returncode, 0, (script, done.stderr))


class Icon(unittest.TestCase):
    def test_the_launcher_gets_the_256_px_picture_upright_in_rgba(self):
        # One entry of 256 px: header, then BGRA from the bottom up, the lowest row blue, the rest red.
        pixels = bytes((255, 0, 0, 255)) * 256 + bytes((0, 0, 255, 255)) * 256 * 255
        ico = struct.pack("<HHHBBBBHHII", 0, 1, 1, 0, 0, 0, 0, 1, 32, 40 + len(pixels), 22) + bytes(40) + pixels
        png = render.icon_png(ico)
        size = struct.unpack_from(">I", png, 33)[0]
        rows = zlib.decompress(png[41:41 + size])
        self.assertEqual(rows[:5], bytes((0, 255, 0, 0, 255)))  # filter 0, then red
        self.assertEqual(rows[-4:], bytes((0, 0, 255, 255)))  # blue at the bottom

    @unittest.skipUnless(make_icon, "needs pillow")
    def test_an_ico_has_five_bitmaps(self):
        frames = [make_icon.Image.new("RGBA", (side, side)) for side in make_icon.SIZES]
        data = make_icon.ico(frames)
        self.assertEqual(struct.unpack_from("<HHH", data), (0, 1, 5))
        self.assertEqual(len(data), (TOOLS.parent / "app/roborumble.ico").stat().st_size)


if __name__ == "__main__":
    unittest.main()

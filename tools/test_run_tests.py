"""uv run --no-project python -I tools/test_run_tests.py"""
import contextlib
import io
import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import run_tests

Outcome = run_tests.Outcome
PASSED = "== {0}\nok   a\n     0.1 s\nBESTANDEN (0 Fehler, 0 übersprungen)\n"


def outcome(case: str, output: str, code: int = 0) -> Outcome:
    return Outcome(case, output, code, 1.0)


class RunTests(unittest.TestCase):
    def test_failures_as_the_program_counts_them(self):
        self.assertEqual(outcome("a", PASSED.format("a")).failures(), 0)
        self.assertEqual(outcome("a", "== a\nFAIL x\nFAIL y\nFEHLGESCHLAGEN (2 Fehler, 0 übersprungen)\n", 1).failures(), 2)
        self.assertEqual(outcome("a", "== a\nok   x\n", 3).failures(), 1, "a crash before the last line")
        self.assertEqual(outcome("a", "", 124).failures(), 1, "time limit, no output")
        self.assertEqual(outcome("a", PASSED.format("a"), 1).failures(), 1, "exit code without a counted failure")

    def test_skipped_case(self):
        o = outcome("a", "== a (übersprungen, braucht Spieldaten)\nBESTANDEN (0 Fehler, 1 übersprungen)\n")
        self.assertTrue(o.skipped())
        self.assertEqual(o.failures(), 0)
        self.assertFalse(outcome("a", PASSED.format("a")).skipped())

    def test_filter_as_the_program(self):
        self.assertTrue(run_tests.selected("mission_a1_x", "mission"))
        self.assertTrue(run_tests.selected("broken_models", "=broken_models"))
        self.assertFalse(run_tests.selected("broken_models_too", "=broken_models"))
        self.assertTrue(run_tests.selected("anything", ""))

    def test_unknown_first_then_the_longest(self):
        order = run_tests.longest_first(["a", "b", "c", "d"], {"a": 1.0, "b": 50.0, "d": 3.0})
        self.assertEqual(order, ["c", "b", "d", "a"])

    def test_results_in_the_format_of_the_program(self):
        outcomes = [outcome("b", "== b\nFAIL x\n     Fortschritt k: 1 von 9\nFEHLGESCHLAGEN (1 Fehler, 0 übersprungen)\n", 1),
                    outcome("a", PASSED.format("a") + "     Fortschritt k: 5 von 9\n"),
                    outcome("s", "== s (übersprungen, braucht Spieldaten)\nBESTANDEN (0 Fehler, 1 übersprungen)\n")]
        text = run_tests.results_json(["a", "b", "s"], outcomes)
        # Byte for byte what anvil src/test_main.cpp write_results prints, also for empty lists.
        self.assertEqual(text, '{\n  "failures": 1,\n  "cases": {\n    "a": true,\n    "b": false\n  },\n'
                               '  "skipped": [\n    "s"\n  ],\n  "progress": {\n    "k": [1, 9]\n  }\n}\n')
        self.assertEqual(json.loads(text)["progress"], {"k": [1, 9]}, "the later case in the program's order wins")
        empty = run_tests.results_json(["a"], [outcome("a", PASSED.format("a"))])
        self.assertEqual(empty, '{\n  "failures": 0,\n  "cases": {\n    "a": true\n  },\n  "skipped": [\n  ],\n'
                                '  "progress": {\n  }\n}\n')

    def test_a_slot_follows_the_build(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder, "roborumble_test.exe")
            exe.write_bytes(b"first")
            Path(folder, "roborumble.exe").write_bytes(b"game")
            programs = run_tests.slot_programs(exe, 2)
            self.assertEqual([p.parent.name for p in programs], ["0", "1"])
            self.assertEqual((programs[1].parent / "roborumble.exe").read_bytes(), b"game", "what the cases start")
            with exe.open("r+b") as build:  # as tools/build.py copies: into the same file
                build.write(b"again")
            run_tests.slot_programs(exe, 2)
            self.assertEqual(programs[0].read_bytes(), b"again")


# A test program with the cases a, b and s: s skips, b does what the name of the game folder says (pass; fail; crash;
# order: fails after a in the same process). Each case writes a picture beside the program, as the real cases do.
FAKE = r'''
import pathlib, sys
def say(text):
    sys.stdout.buffer.write(text.encode("utf-8"))
if sys.argv[1] == "--list":
    say("a\nb\ns\n")
    sys.exit(0)
mode, filter_ = pathlib.Path(sys.argv[1]).name, sys.argv[2]
ran, failures = [], 0
for case in [c for c in "abs" if (c == filter_[1:] if filter_.startswith("=") else filter_ in c)]:
    pathlib.Path("shots", "deep").mkdir(parents=True, exist_ok=True)
    pathlib.Path("shots", "deep", case + ".png").write_bytes(case.encode())
    if case == "s":
        say("== s (übersprungen, braucht Spieldaten)\n")
        continue
    if case == "b" and mode == "crash":
        say("== b\n")
        sys.exit(3)
    failed = case == "b" and (mode == "fail" or mode == "order" and "a" in ran)
    say(f"== {case}\n" + ("FAIL x\n" if failed else "ok   x\n"))
    failures += failed
    ran.append(case)
say(f"{'FEHLGESCHLAGEN' if failures else 'BESTANDEN'} ({failures} Fehler, {3 - len(ran)} übersprungen)\n")
sys.exit(1 if failures else 0)
'''


class Run(unittest.TestCase):
    """run() itself: the exit code, test-results.json and the pictures, with a test program that fakes the cases."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = Path(folder.name)
        script = self.folder / "fake.py"
        script.write_text(FAKE, encoding="utf-8")
        if sys.platform == "win32":
            self.exe = self.folder / "bin" / "roborumble_test.cmd"
            text = f'@"{sys.executable}" -I "{script}" %*\n'
        else:
            self.exe = self.folder / "bin" / "roborumble_test"
            text = f'#!/bin/sh\nexec "{sys.executable}" -I "{script}" "$@"\n'
        self.exe.parent.mkdir()
        self.exe.write_text(text, encoding="utf-8")
        self.exe.chmod(0o755)

    def run_tests(self, mode: str, filter_: str = "") -> int:
        with contextlib.redirect_stdout(io.StringIO()):
            return run_tests.run(self.exe, mode, filter_, 2)

    def results(self) -> dict:
        return json.loads((self.exe.parent / "test-results.json").read_text(encoding="utf-8"))

    def test_green_run(self):
        self.assertEqual(self.run_tests("pass"), 0)
        self.assertEqual(self.results(), {"failures": 0, "cases": {"a": True, "b": True}, "skipped": ["s"],
                                          "progress": {}})
        times = json.loads((self.exe.parent / "test-times.json").read_text(encoding="utf-8"))
        self.assertEqual(sorted(times), ["a", "b", "s"])

    def test_a_failed_case_fails_the_run(self):
        self.assertEqual(self.run_tests("fail"), 1)
        self.assertEqual(self.results()["failures"], 1)
        self.assertFalse(self.results()["cases"]["b"])

    def test_a_crash_fails_the_run(self):
        self.assertEqual(self.run_tests("crash"), 1)
        self.assertEqual(self.results()["failures"], 1)

    def test_a_filter_writes_no_results(self):
        self.assertEqual(self.run_tests("fail", "a"), 0)
        self.assertFalse((self.exe.parent / "test-results.json").exists())
        self.assertEqual(self.run_tests("fail", "b"), 1)

    def test_nothing_ran_is_no_green_run(self):
        self.assertEqual(self.run_tests("pass", "zzz"), 1)

    def test_one_process_finds_a_case_that_fails_after_another(self):
        self.assertEqual(self.run_tests("order"), 0, "each case alone passes")
        for mode, code in (("order", 1), ("pass", 0)):
            done = subprocess.run([sys.executable, "-I", run_tests.__file__, "--exe", self.exe, "--game", mode,
                                   "--one-process"], capture_output=True, encoding="utf-8", errors="replace")
            self.assertEqual(done.returncode, code, mode)
            self.assertIn("== b\n", done.stdout, "the output of the program")

    def test_pictures_end_up_beside_the_program(self):
        self.run_tests("pass")
        shots = self.exe.parent / "shots" / "deep"
        self.assertEqual(sorted(p.name for p in shots.iterdir()), ["a.png", "b.png", "s.png"])
        for slot in (self.exe.parent / "run").iterdir():
            self.assertEqual(sorted(p.name for p in slot.iterdir()), [self.exe.name], "nothing left in the slot")

    def test_a_picture_left_in_an_unused_slot_does_not_replace_a_fresh_one(self):
        fresh = self.exe.parent / "shots" / "deep" / "a.png"
        for one_process in (False, True):
            stale = self.exe.parent / "run" / "5" / "shots" / "deep" / "a.png"  # of an aborted run with more slots
            stale.parent.mkdir(parents=True, exist_ok=True)
            stale.write_bytes(b"old")
            if one_process:
                subprocess.run([sys.executable, "-I", run_tests.__file__, "--exe", self.exe, "--game", "pass",
                                "--one-process", "=a"], capture_output=True, check=True)
            else:
                self.assertEqual(self.run_tests("pass", "=a"), 0, "one case, so slot 0 alone")
            mode = "one process" if one_process else "one per case"
            self.assertEqual(fresh.read_bytes(), b"a", mode)
            self.assertFalse(stale.exists(), f"{mode}: a later run on slot 5 would move it over the fresh picture")


if __name__ == "__main__":
    unittest.main()

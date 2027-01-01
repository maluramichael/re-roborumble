"""uv run --no-project python -I tools/test_run_tests.py"""
import json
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


if __name__ == "__main__":
    unittest.main()

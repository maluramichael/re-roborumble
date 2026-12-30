"""Test for release.py: the shape of the release notes and the files a release needs.
Run: uv run --no-project python -I tools/test_release.py"""
import contextlib
import importlib.util
import io
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("release", HERE / "release.py")
release = importlib.util.module_from_spec(spec)
spec.loader.exec_module(release)

GOOD = "> [!WARNING]\n> Barely tested.\n\nre-x 0.6.0 is a new engine.\n\n## New since 0.5.0\n\n- A thing.\n"


class Notes(unittest.TestCase):
    def test_good_notes_pass(self) -> None:
        self.assertEqual(release.notes_problems(GOOD, "0.6.0", "0.5.0"), [])
        self.assertEqual(release.notes_problems(GOOD.replace("\n", "\r\n"), "v0.6.0", "v0.5.0"), [])
        self.assertEqual(release.notes_problems(GOOD.replace("since 0.5.0", "since v0.5.0"), "0.6.0", "0.5.0"), [])

    def test_missing_box(self) -> None:
        text = GOOD.replace("> [!WARNING]\n", "")
        self.assertEqual(release.notes_problems(text, "0.6.0", "0.5.0"),
                         ["the first line is not '> [!WARNING]' (templates/docs/warning-box.md)"])

    def test_missing_heading_and_wrong_previous_version(self) -> None:
        wanted = ["there is no line '## New since 0.5.0'"]
        for text in (GOOD.replace("## New since 0.5.0", "**New since 0.5.0**"), GOOD.replace("since 0.5.0", "since 0.4.0")):
            self.assertEqual(release.notes_problems(text, "0.6.0", "0.5.0"), wanted)

    def test_version_not_named(self) -> None:
        for text in (GOOD.replace("re-x 0.6.0", "re-x"), GOOD.replace("re-x 0.6.0", "re-x 10.6.0 0.6.01")):
            self.assertEqual(release.notes_problems(text, "0.6.0", "0.5.0"), ["the notes do not name 0.6.0"])

    def test_first_release(self) -> None:
        text = GOOD.replace("## New since 0.5.0", "## First release")
        self.assertEqual(release.notes_problems(text, "0.6.0", None), [])
        self.assertEqual(release.notes_problems(GOOD, "0.6.0", None), ["there is no line '## First release'"])

    def test_the_notes_of_the_repo_have_the_shape(self) -> None:
        cmake = (HERE.parent / "CMakeLists.txt").read_text(encoding="utf-8")
        version = re.search(r"project\(\S+ VERSION ([0-9.]+)", cmake)[1]
        text = (HERE / "release-notes.md").read_text(encoding="utf-8")
        found = re.search(r"^## New since v?([0-9.]+)", text, re.M)
        self.assertEqual(release.notes_problems(text, version, found[1] if found else None), [])

    def test_previous_version_is_the_highest_tag_below(self) -> None:
        tags = ["v0.9.0", "v0.10.0", "v0.11.0", "v1.0.0-rc1", "nightly", "v0.2.0"]
        self.assertEqual(release.previous_version(tags, "0.11.0"), "0.10.0")
        self.assertEqual(release.previous_version(tags, "1.0.0"), "0.11.0")
        self.assertIsNone(release.previous_version(tags, "0.2.0"))


class Files(unittest.TestCase):
    def test_missing_release_files(self) -> None:
        uploaded = ["re-x-setup", "test-results"]
        self.assertEqual(release.missing_release_files(uploaded, []), [])
        self.assertEqual(release.missing_release_files(uploaded, ["re-x-setup"]), [])
        self.assertEqual(release.missing_release_files(uploaded, ["re-x-setup", "re-x-portable", "re-x-linux"]),
                         ["re-x-portable", "re-x-linux"])


class Tag(unittest.TestCase):
    """main() with a made up git and gh: what is asked from GitHub and when the release is refused."""

    def release(self, promised: list[str], uploaded: list[str]) -> list[tuple[str, ...]]:
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        repo = Path(folder.name)
        (repo / "tools").mkdir()
        (repo / "CMakeLists.txt").write_text("project(re-x VERSION 0.6.0)\n", encoding="utf-8")
        (repo / "tools/release-notes.md").write_text(GOOD, encoding="utf-8")
        calls: list[tuple[str, ...]] = []

        def run(*args: str) -> str:
            calls.append(args)
            if args[:2] == ("git", "rev-parse"):
                return "a" * 40
            if args[:2] == ("git", "tag") and len(args) == 3:
                return "v0.5.0"
            if args[:3] == ("git", "remote", "get-url"):
                return "git@github.com:someone/re-x.git"
            if args[:3] == ("gh", "run", "list"):
                return json.dumps([{"conclusion": "failure", "databaseId": 1}, {"conclusion": "success", "databaseId": 2}])
            if args[:2] == ("gh", "api"):
                return json.dumps({"artifacts": [{"name": name} for name in uploaded]})
            return ""

        old = release.REPO, release.run, release.RELEASE_FILES, sys.argv
        release.REPO, release.run, release.RELEASE_FILES, sys.argv = repo, run, promised, ["release.py", "--dry-run"]
        try:
            with contextlib.redirect_stdout(io.StringIO()):
                release.main()
        finally:
            release.REPO, release.run, release.RELEASE_FILES, sys.argv = old
        return calls

    def test_artifacts_of_the_green_run_are_asked(self) -> None:
        calls = self.release(["re-x-setup"], ["re-x-setup"])
        self.assertIn(("gh", "api", "repos/someone/re-x/actions/runs/2/artifacts?per_page=100"), calls)

    def test_nothing_promised_asks_nothing(self) -> None:
        self.assertFalse([c for c in self.release([], []) if c[:2] == ("gh", "api")])

    def test_a_missing_file_refuses_the_release(self) -> None:
        with self.assertRaisesRegex(SystemExit, "re-x-portable"):
            self.release(["re-x-setup", "re-x-portable"], ["re-x-setup"])


if __name__ == "__main__":
    unittest.main()

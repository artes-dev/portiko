"""Duplicate Finder uses the active pane and only returns selection proposals."""
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path

APP = Path(__file__).resolve().parents[1] / "build" / "bloodfile"


class DuplicateTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.names = ["a", "b", "nested/c", "same-size", "unique", "empty", "zero\nü"]
        (self.root / "nested").mkdir()
        data = b"example" * 72000
        for name, body in zip(self.names, [data, data, data, data[:-1] + b"z", b"solo", b"", b""]):
            (self.root / name).write_bytes(body)

    def find(self, selection=(), visible=None, fail=False):
        req = dict(version=1, command="duplicates", directory=str(self.root),
                   selection=selection, viewFiles=self.names if visible is None else visible)
        result = subprocess.run([APP, "--duplicates"], input=json.dumps(req), capture_output=True,
                                text=True, timeout=5)
        self.assertEqual(result.returncode, int(fail), result.stderr)
        if not fail:
            return {row["id"]: row["checked"] for row in json.loads(result.stdout)["items"]}

    def test_grouping_and_selection(self):
        self.assertEqual(self.find(), {"a": False, "b": True, "nested/c": True,
                                       "empty": False, "zero\nü": True})
        self.assertEqual(self.find(["b"]), {"a": True, "b": False, "nested/c": True})
        self.assertEqual(self.find(["a", "b"]), {"a": False, "b": True})
        self.assertEqual(self.find(["unique"]), {})
        self.assertEqual(self.find(visible=["a", "unique", "same-size"]), {})
        self.assertTrue(all((self.root / name).is_file() for name in self.names))

    def test_leave_original_unchecked(self):
        for name in ("Report.pdf", "Report (copy).pdf"):
            (self.root / name).write_bytes(b"document")
        self.assertEqual(self.find(visible=["Report (copy).pdf", "Report.pdf"]),
                         {"Report.pdf": False, "Report (copy).pdf": True})

    def test_aliases_and_invalid_paths(self):
        os.link(self.root / "a", self.root / "hard")
        (self.root / "link").symlink_to("a")
        (self.root / "directory-link").symlink_to("nested")
        self.assertEqual(self.find(visible=["a", "hard", "link", "directory-link/c", "missing"]), {})
        for bad in ["/tmp", "../other", "nested//c", "a\0b"]:
            self.find(visible=[bad], fail=True)


if __name__ == "__main__":
    unittest.main()

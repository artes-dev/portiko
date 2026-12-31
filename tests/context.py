"""Worker operations exposed by the file context menu."""

import json
import subprocess
import tempfile
import unittest
from pathlib import Path


BUILD = Path(__file__).resolve().parents[1] / "build"


class ContextActions(unittest.TestCase):
    def setUp(self):
        fixture = tempfile.TemporaryDirectory(dir=BUILD)
        self.addCleanup(fixture.cleanup)
        self.path = Path(fixture.name) / "sample"
        self.path.mkdir()

    def invoke(self, verb, files, name, fail=False):
        result = subprocess.run(
            [BUILD / "bloodfile", "--op", self.path],
            input=json.dumps(dict(verb=verb, files=files, name=name)),
            text=True, capture_output=True, timeout=10,
        )
        self.assertEqual(result.returncode, int(fail), result.stderr)
        if fail:
            self.assertTrue(result.stderr)

    def test_duplicate_file(self):
        source = self.path / "-x $(touch surprise) & ü.txt"
        source.write_text("first")
        source.chmod(0o750)
        dest = self.path / "--second.txt"
        self.invoke("duplicate", [source.name], dest.name)
        self.assertEqual(dest.read_text(), "first")
        self.assertEqual(dest.stat().st_mode, source.stat().st_mode)
        self.assertFalse(dest.samefile(source))
        self.assertFalse((self.path / "surprise").exists())

    def test_relative_link_and_folder_copy(self):
        source = self.path / "folder"
        source.mkdir()
        (source / "file").write_text("from folder")
        (source / "link").symlink_to("file")
        self.invoke("duplicate", [source.name], "copy")
        self.invoke("symlink", ["copy"], "alias")
        moved = self.path.rename(self.path.with_name("moved"))
        self.assertEqual((moved / "alias").readlink(), Path("copy"))
        self.assertEqual((moved / "alias/link").readlink(), Path("file"))
        self.assertEqual((moved / "alias/link").read_text(), "from folder")

    def test_no_overwrite_or_merge(self):
        (self.path / "file").write_text("original")
        (self.path / "folder").mkdir()
        (self.path / "folder/child").touch()
        (self.path / "other").mkdir()
        (self.path / "broken").symlink_to("missing")
        for verb in ("duplicate", "symlink"):
            for dest in ("file", "other", "broken", "folder"):
                self.invoke(verb, ["folder"], dest, fail=True)
        self.assertEqual((self.path / "file").read_text(), "original")
        self.assertEqual((self.path / "broken").readlink(), Path("missing"))
        self.assertFalse((self.path / "missing").exists())
        self.assertEqual(list((self.path / "other").iterdir()), [])

    def test_must_use_single_direct_child(self):
        (self.path / "file").touch()
        (self.path.parent / "outside").touch()
        for verb in ("duplicate", "symlink"):
            for sources in ([], ["../outside"], ["."], ["file", "file"], ["missing"]):
                self.invoke(verb, sources, "alias", fail=True)
            for name in ("../escape", "", ".", "folder/sub"):
                self.invoke(verb, ["file"], name, fail=True)
        self.assertEqual(list(self.path.iterdir()), [self.path / "file"])
        self.assertFalse((self.path.parent / "escape").exists())


if __name__ == "__main__":
    unittest.main()

import hashlib
import json
import os
import struct
import subprocess as sp
import tempfile
import time
import unittest
from pathlib import Path

root = Path(__file__).resolve().parents[1]
app = root / "build/bloodfile"


class WorkerTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory(dir=root / "build")
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        self.path = self.base / "folder"
        self.path.mkdir()

    def execute(self, verb, data, fail=False, flags=()):
        cmd = [app, "--" + verb]
        if verb not in ("offline", "inventory"):
            cmd.append(self.path)
        cmd.extend(flags)
        env = dict(
            os.environ,
            XDG_DATA_HOME=str(self.base / "data"),
            GIT_CONFIG_GLOBAL="/dev/null",
            GIT_CONFIG_NOSYSTEM="1",
        )
        body = data if isinstance(data, str) else json.dumps(data)
        p = sp.run(cmd, input=body, text=True, capture_output=True, env=env, timeout=10)
        self.assertEqual(p.returncode, int(fail), p.stderr)
        if fail:
            self.assertTrue(p.stderr)
        return p.stdout

    def plan(self, names, fail=False, intent=None):
        if intent is None:
            intent = json.loads(
                self.execute(
                    "offline",
                    "rename the files in this folder to include an integer suffix numbering them by creation date",
                )
            )
        result = self.execute("plan", dict(files=names, intent=intent), fail)
        return None if fail else json.loads(result)

    def test_birth_order_extension_undo(self):
        (self.path / "z.dat").write_text("first")
        time.sleep(0.04)
        (self.path / "a.tar.gz").write_text("second")
        os.utime(self.path / "a.tar.gz", (1, 1))
        (self.path / "dir").mkdir()
        (self.path / "link").symlink_to("z.dat")
        steps = self.plan(["dir", "link", "a.tar.gz", "z.dat"])
        self.assertEqual([s["after"] for s in steps], ["z_1.dat", "a.tar_2.gz"])
        back = json.loads(self.execute("apply", steps))
        self.assertEqual((self.path / "a.tar_2.gz").read_text(), "second")
        self.execute("apply", back)
        self.assertEqual((self.path / "z.dat").read_text(), "first")
        self.assertTrue((self.path / "link").is_symlink())
        self.assertTrue((self.path / "dir").is_dir())

    def test_ranked_find(self):
        (self.path / "a").write_text("small")
        (self.path / "b").write_text("much larger")
        (self.path / "dir").mkdir()
        req = json.loads(self.execute("offline", "show my 1 largest files"))
        found = self.plan(["a", "b", "dir"], intent=req)
        self.assertEqual([f["before"] for f in found], ["b"])

    def test_folder_answers(self):
        folder = self.path / "Inter"
        (folder / "static").mkdir(parents=True)
        for name in ["Regular.ttf", "Italic.OTF", "OFL.txt", "README.TXT", "static/nested.ttf"]:
            (folder / name).touch()
        request = json.loads(self.execute("offline", "what is in the folder Inter?"))
        self.assertEqual(
            self.execute("answer", request),
            "Inter contains 2 font files, 2 text files and a subfolder.",
        )
        for question, result in [
            ("How many fonts are in Inter?", "Inter contains 2 font files."),
            ("How many .ttf files are in Inter?", "Inter contains 1 TTF file."),
            ("How many images are in Inter?", "Inter contains 0 images."),
        ]:
            self.assertEqual(self.execute("answer", self.execute("offline", question)), result)
        (folder / "Regular.ttf").unlink()
        (folder / "cover.png").touch()
        (folder / ".private").touch()
        (folder / "alias").symlink_to(self.base)
        self.assertEqual(
            self.execute("answer", request),
            "Inter contains a font file, 2 text files, an image, a symbolic link and a subfolder. "
            "Hidden items are excluded.",
        )
        count = dict(action="count", text="Inter", extension="txt")
        self.assertEqual(self.execute("answer", count, flags=["h"]), "Inter contains 2 TXT files.")
        count["extension"] = ""
        self.assertEqual(self.execute("answer", count, flags=["h"]), "Inter contains 5 files.")
        self.assertEqual(self.execute("answer", dict(action="summary")), "folder contains a subfolder.")

    def test_empty_and_unavailable_folders(self):
        summary = dict(action="summary")
        self.assertEqual(self.execute("answer", summary), "folder is empty.")
        (self.path / ".hidden").mkdir()
        self.assertIn("no visible items", self.execute("answer", summary))
        (self.path / "link").symlink_to(self.base)
        (self.path / "file").touch()
        for name in ["..", ".", "link", "file", "../folder", "/tmp", "missing", ".hidden", "a\0b"]:
            self.execute("answer", dict(summary, text=name), fail=True)
        self.execute("answer", dict(action="number"), fail=True)
        self.assertTrue((self.path / "file").is_file())

    def test_races(self):
        for name in ("a", "b"):
            (self.path / name).write_text("keep")
        steps = self.plan(["a", "b"])
        (self.path / steps[-1]["after"]).write_text("existing")
        self.execute("apply", steps, True)
        self.assertEqual((self.path / "a").read_text(), "keep")
        self.assertEqual((self.path / steps[-1]["after"]).read_text(), "existing")
        self.plan(["a", "b"], True)
        steps = self.plan(["a"], intent=dict(action="prefix", text="X"))
        (self.path / "a").write_text("changed")
        self.execute("apply", steps, True)
        self.assertFalse((self.path / "Xa").exists())

    def test_reject_untrusted_intents(self):
        (self.path / "file").touch()
        self.plan(["file"], True, dict(action="shell", text="true"))
        self.plan(["file"], True, dict(action="prefix", text="../"))
        self.plan(["../file"], True, dict(action="number"))
        self.plan(["file"], True, dict(action="replace", text=""))
        self.execute("apply", [dict(before="file", after="../file", identity="")], True)

    def test_ops(self):
        def op(verb, files=(), name="", fail=False):
            return self.execute("op", dict(verb=verb, files=files, name=name), fail)

        op("mkdir", name="docs")
        op("create", name="draft")
        op("create", name="draft", fail=True)
        op("rename", ["draft"], "F")
        op("rename", ["F"], "docs", True)
        source = self.base / "file with spaces"
        source.write_text("contents")
        op("copy", [str(source)])
        self.assertEqual((self.path / source.name).read_text(), "contents")
        op("copy", [str(source)], fail=True)
        moved = self.base / "-test"
        moved.write_text("moved")
        op("move", [str(moved)])
        self.assertFalse(moved.exists())
        self.assertEqual((self.path / moved.name).read_text(), "moved")
        op("trash", ["F"])
        self.assertFalse((self.path / "F").exists())
        self.assertTrue((self.base / "data/Trash/files/F").exists())

    def test_scan(self):
        (self.path / "folder").mkdir()
        (self.path / "folder" / "target").touch()
        (self.path / "folder" / "cycle").symlink_to(self.path)
        (self.path / ".hidden").touch()
        (self.path / "café\nname").write_text("test")

        def scan(*args):
            out = sp.check_output([app, "--scan", self.path, *args], timeout=3)
            results = {}
            pos = 0
            while pos < len(out):
                kind, size, modified, birth = struct.unpack_from("<BQQQ", out, pos)
                end = out.index(b"\0", pos + 25)
                name = out[pos + 25 : end].decode()
                self.assertNotIn(name, results)
                results[name] = (kind, size)
                pos = end + 1
            return results

        self.assertEqual(
            scan(),
            {
                "café\nname": (0, 4),
                "folder": (1, (self.path / "folder").stat().st_size),
            },
        )
        self.assertIn(".hidden", scan("h"))
        self.assertEqual(scan("r", "TARGET"), {"folder/target": (0, 0)})

        # Exercise parallel metadata, including a partial final block and a symlink.
        (self.path / "link").symlink_to("folder")
        expected = scan("h")
        for i in range(4251):
            name = f"item-{i}"
            expected[name] = (0, (self.path / name).write_bytes(str(i).encode()))
        self.assertEqual(scan("h"), expected)
        del expected[".hidden"]
        self.assertEqual(scan(), expected)
        self.assertEqual(scan("r", "TARGET"), {"folder/target": (0, 0)})

    def test_git(self):
        def raw(*args):
            sp.check_call(
                [
                    "git",
                    "-c",
                    "core.hooksPath=/dev/null",
                    "-c",
                    "user.name=test",
                    "-c",
                    "user.email=test@example.org",
                    "-c",
                    "commit.gpgSign=false",
                    *args,
                ],
                cwd=self.path,
                stdout=sp.DEVNULL,
            )

        def git(verb, files=()):
            return self.execute("git", dict(verb=verb, files=files))

        raw("init", "-b", "topic")
        (self.path / "file").write_text("old\n")
        raw("add", "file")
        raw("commit", "-m", "initial")
        (self.path / "file").write_text("new\n")
        (self.path / "*").touch()
        raw("branch", "other")
        self.assertIn("other", git("branches"))
        self.execute("git", dict(verb="switch", name="other"), True)
        report = json.loads(git("status"))
        self.assertEqual(report["branch"], "topic")
        self.assertEqual(report["changes"], {"file": "M", "*": "??"})
        self.assertIn("+new", git("diff"))
        git("stage", ["*"])
        self.assertNotIn("+new", git("staged"))
        git("unstage", ["*"])
        self.assertIn("initial", git("log"))
        git("stage", ["file"])
        self.assertIn("+new", git("staged"))
        git("unstage", ["file"])
        self.assertFalse(git("staged"))
        (self.path / "*").unlink()
        (self.path / "file").write_text("old\n")
        self.execute("git", dict(verb="switch", name="other"))
        self.assertEqual(json.loads(git("status"))["branch"], "other")

    def test_plugins(self):
        (self.path / "notes.txt").write_text("hello")
        req = json.dumps(
            dict(version=1, directory=str(self.path), selection=["notes.txt"])
        )

        def plugin(path):
            return sp.check_output([root / path], input=req, text=True)

        self.assertIn("5 B", plugin("build/plugins/Storage breakdown"))
        self.assertIn(hashlib.sha256(b"hello").hexdigest(), plugin("plugins/digest.py"))

    def test_storage_commands(self):
        data = dict(version=1, directory=str(self.path), selection=[], command="largest")
        self.assertEqual(json.loads(self.execute("inventory", data)), [])
        (self.path / ".hidden").write_text("excluded" * 20)
        (self.path / "zero.txt").touch()
        self.assertEqual(json.loads(self.execute("inventory", data)), ["zero.txt"])
        sub = self.path / "docs"
        sub.mkdir()
        (sub / "nested.txt").write_text("hello")
        (self.path / "symlink").symlink_to(sub / "nested.txt")
        for name in ["z.txt", "a file.txt"]:
            (self.path / name).write_text("abc")
        self.assertEqual(json.loads(self.execute("inventory", data)), ["a file.txt"])
        self.assertIn("1 file   ·   5 B", self.execute("inventory", dict(data, command="report", selection=["docs"])))
        self.execute("inventory", dict(data, command="unknown"), fail=True)


if __name__ == "__main__":
    unittest.main(verbosity=2)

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
        if verb != "inventory":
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
            intent = dict(action="number", order="created")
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

    def test_batch_options(self):
        files = ["A.jpg", "Z.jpg"]
        for name in files:
            (self.path / name).touch()
        for options, expected in [
            (dict(action="number", descending=True), ["Z_1.jpg", "A_2.jpg"]),
            (dict(action="prefix", text="pre-"), ["pre-A.jpg", "pre-Z.jpg"]),
            (dict(action="suffix", text="-draft"), ["A-draft.jpg", "Z-draft.jpg"]),
            (dict(action="replace", text=".jpg", replacement=".jpeg"), ["A.jpeg", "Z.jpeg"]),
            (dict(action="lowercase"), ["a.jpg", "z.jpg"]),
        ]:
            with self.subTest(options=options):
                plan = self.plan(files, intent=options)
                self.assertEqual([step["after"] for step in plan], expected)

    def test_ranked_find(self):
        (self.path / "a").write_text("small")
        (self.path / "b").write_text("much larger")
        (self.path / "dir").mkdir()
        req = dict(action="find", order="size", descending=True, limit=1)
        found = self.plan(["a", "b", "dir"], intent=req)
        self.assertEqual([f["before"] for f in found], ["b"])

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

    def test_copy_metadata_and_conflicts(self):
        source = self.base / "Downloads"
        source.mkdir()
        original = source / "report #1%.txt"
        original.write_bytes(b"payload")
        os.utime(original, (1, 1))
        self.execute("op", dict(verb="copy", files=[str(original)]))
        self.assertEqual((self.path / original.name).stat().st_mtime, 1)
        request = dict(verb="copy", files=[str(source)], portable=True)
        self.execute("op", request)
        copied = self.path / source.name / original.name
        self.assertEqual(copied.read_bytes(), b"payload")
        self.assertNotEqual(copied.stat().st_mtime, 1)
        original.write_bytes(b"changed")
        self.execute("op", request, fail=True)
        self.assertEqual(copied.read_bytes(), b"payload")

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

        # Cross the first flush, multiple read-ahead batches and a short tail.
        (self.path / "link").symlink_to("folder")
        (self.path / "dangling").symlink_to("missing")
        os.mkfifo(self.path / "pipe")
        invalid = os.fsdecode(b"invalid-\xff")
        (self.path / invalid).touch()
        expected = scan("h")
        self.assertNotIn(invalid, expected)
        self.assertEqual(expected["link"], (2, len("folder")))
        self.assertEqual(expected["dangling"], (2, len("missing")))
        self.assertEqual(expected["pipe"], (3, 0))
        for i in range(14251):
            name = f"item-{i}"
            expected[name] = (0, (self.path / name).write_bytes(str(i).encode()))
        for name in ("é" * 120 + ".txt", ".last", "new\nline"):
            expected[name] = (0, (self.path / name).write_bytes(b"end"))
        names = scan("h")
        self.assertEqual(names, expected)
        self.assertEqual(list(scan("hn").items()), list(names.items()))
        with os.scandir(self.path) as entries:
            self.assertEqual(list(names), [e.name for e in entries if e.name != invalid])
        del expected[".hidden"]
        del expected[".last"]
        visible = scan()
        self.assertEqual(visible, expected)
        self.assertEqual(list(visible), [n for n in names if not n.startswith(".")])
        self.assertEqual(scan("r", "TARGET"), {"folder/target": (0, 0)})

    def test_scan_flush_boundary(self):
        # A full first block followed by EOF must be emitted exactly once.
        # Hidden entries must not count towards that block.
        for i in range(600):
            (self.path / f".hidden-{i}").touch()
        names = []
        for i in range(257):
            name = f"{i:04d}"
            (self.path / name).touch()
            names.append(name.encode() + b"\0")
            if len(names) < 255:
                continue
            data = sp.check_output([app, "--scan", self.path], timeout=3)
            self.assertEqual(len(data), 30 * len(names))
            self.assertCountEqual([data[j + 25 : j + 30] for j in range(0, len(data), 30)], names)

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

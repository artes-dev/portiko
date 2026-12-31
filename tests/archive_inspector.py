"""Archive Inspector end-to-end checks in isolated disposable directories."""

import io
import json
import stat
import subprocess
import tarfile
import tempfile
import unittest
import zipfile
from pathlib import Path


WORKER = Path(__file__).resolve().parents[1] / "plugins/bundled/archive-inspector.py"


class ArchiveInspector(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.base = self.root / "files"
        self.base.mkdir()

    def invoke(self, name, choices=None, fail=False):
        request = dict(version=1, directory=str(self.base), selection=[name], command="inspect")
        if choices is not None:
            request.update(command="extract", choices=choices)
        result = subprocess.run([WORKER], text=True, input=json.dumps(request), capture_output=True,
                                timeout=10, cwd=self.root)
        if fail:
            self.assertNotEqual(result.returncode, 0)
            self.assertTrue(result.stderr)
            self.assertNotIn("Traceback", result.stderr)
            self.assertFalse(result.stdout)
            return result.stderr
        self.assertEqual(result.returncode, 0, result.stderr)
        return json.loads(result.stdout) if choices is None else result.stdout

    def test_manifest_and_selective_zip(self):
        spec = json.loads(WORKER.with_suffix(".py.json").read_text())
        self.assertEqual(spec["name"], "Archive Inspector")
        cmd, = spec["commands"]
        self.assertEqual((cmd["id"], cmd["result"], cmd["next"]), ("inspect", "choices", "extract"))
        dest = self.base / "nested" / "sample extracted"
        dest.mkdir(parents=True)
        (dest / "existing").write_text("keep")
        name = "nested/sample.ZIP"
        member = "folder/- # 文\nreport.txt"
        with zipfile.ZipFile(self.base / name, "w", compression=zipfile.ZIP_DEFLATED) as z:
            z.writestr("folder/", b"")
            z.writestr(member, b"x" * 1536)
            z.writestr("extra.txt", b"skip")
        info = self.invoke(name)
        self.assertEqual(info["action"], "Extract selected")
        item, other = info["items"]
        self.assertNotEqual(item["id"], other["id"])
        self.assertEqual(item["label"], member.replace("\n", r"\n"))
        self.assertEqual(item["detail"], "1.5 KiB")
        self.assertEqual(len(list(dest.parent.iterdir())), 2, "Inspection wrote files")
        report = self.invoke(name, [item["id"]])
        output = dest.with_name("sample extracted (2)")
        self.assertIn(output.name, report)
        self.assertEqual((output / member).read_bytes(), b"x" * 1536)
        self.assertFalse((output / "extra.txt").exists())
        self.assertEqual((dest / "existing").read_text(), "keep")

    def test_skip_unsafe_members_and_ambiguous_names(self):
        link = zipfile.ZipInfo("link")
        link.external_attr = (stat.S_IFLNK | 0o777) << 16
        with zipfile.ZipFile(self.base / "unsafe.zip", "w") as z:
            z.writestr(link, "../../outside")
            for path in ("../../outside", "/absolute", "a/../bad", "C:/data", r"..\outside",
                         "duplicate", "./duplicate", "ok.txt"):
                z.writestr(path, b"contents")
        info = self.invoke("unsafe.zip")
        self.assertIn("Skipped 8", info["summary"])
        item, = info["items"]
        self.assertEqual(item["label"], "ok.txt")
        self.invoke("unsafe.zip", [item["id"]])
        self.assertFalse((self.root / "outside").exists())
        self.assertEqual([p.name for p in (self.base / "unsafe extracted").iterdir()], ["ok.txt"])

    def test_tar_regular_files_only(self):
        for ext, mode in (("tar", "w"), ("tar.gz", "w:gz"), ("txz", "w:xz"), ("tbz", "w:bz2")):
            with self.subTest(ext=ext):
                name = f"archive-{ext}.{ext}"
                with tarfile.open(self.base / name, mode) as tar:
                    for path, kind in [("./folder/", tarfile.DIRTYPE), ("alias", tarfile.SYMTYPE),
                                       ("hardlink", tarfile.LNKTYPE), ("pipe", tarfile.FIFOTYPE),
                                       ("./folder/run", tarfile.REGTYPE), ("./empty", tarfile.REGTYPE)]:
                        t = tarfile.TarInfo(path)
                        t.type, t.mode = kind, 0o7777
                        if t.islnk() or t.issym():
                            t.linkname = "../../target"
                        data = b"test" if path.endswith("run") else b""
                        t.size = len(data)
                        tar.addfile(t, io.BytesIO(data))
                info = self.invoke(name)
                self.assertEqual([row["label"] for row in info["items"]], ["folder/run", "empty"])
                self.invoke(name, [row["id"] for row in reversed(info["items"])])
                output = self.base / f"archive-{ext} extracted"
                self.assertFalse((output / "folder/run").stat().st_mode & 0o7111)
                self.assertEqual((output / "folder/run").read_bytes(), b"test")
                self.assertEqual((output / "empty").stat().st_size, 0)

    def test_invalid_choices_and_replaced_archive(self):
        name = "data.zip"
        with zipfile.ZipFile(self.base / name, "w") as z:
            z.writestr("readme", "first")
        key = self.invoke(name)["items"][0]["id"]
        for choices in ([], [key, key], ["../outside"], [None], key):
            self.invoke(name, choices, fail=True)
        with zipfile.ZipFile(self.base / "new.zip", "w") as z:
            z.writestr("readme", "other")
        (self.base / "new.zip").replace(self.base / name)
        self.assertIn("changed", self.invoke(name, [key], fail=True))
        self.assertFalse((self.base / "data extracted").exists())

    def test_malformed_data_rolls_back_partial_output(self):
        name = "bad.zip"
        file = self.base / name
        with zipfile.ZipFile(file, "w") as z:
            z.writestr("first", b"okay")
            z.writestr("second", b"original")
        file.write_bytes(file.read_bytes().replace(b"original", b"modified"))
        keys = [row["id"] for row in self.invoke(name)["items"]]
        self.invoke(name, keys, fail=True)
        self.assertEqual(list(self.base.iterdir()), [file])

    def test_invalid_inputs(self):
        file = self.base / "fake.zip"
        file.write_text("broken")
        (self.base / "link.zip").symlink_to(file)
        (self.base / "dir").symlink_to(self.root, target_is_directory=True)
        with zipfile.ZipFile(self.root / "outside.zip", "w") as z:
            z.writestr("data", "outside")
        for name in ("fake.zip", "link.zip", "..", "dir/outside.zip", "../outside.zip",
                     str(self.root / "outside.zip")):
            self.invoke(name, fail=True)

    def test_limit_expanded_tar_before_extraction(self):
        item = tarfile.TarInfo("oversized")
        item.size = 3 * 1024**3
        (self.base / "oversized.tar").write_bytes(item.tobuf())
        self.assertIn("2 GiB", self.invoke("oversized.tar", fail=True))

    def test_limit_selected_bytes_without_unpacking(self):
        item = tarfile.TarInfo("large")
        item.size = 513 * 1024**2
        with (self.base / "large.tar").open("wb") as f:
            f.write(item.tobuf())
            # A sparse test fixture keeps both disk use and startup cost small.
            f.truncate(f.tell() + item.size + 1024)
        key = self.invoke("large.tar")["items"][0]["id"]
        self.assertIn("512 MiB", self.invoke("large.tar", [key], fail=True))
        self.assertFalse((self.base / "large extracted").exists())


if __name__ == "__main__":
    unittest.main()

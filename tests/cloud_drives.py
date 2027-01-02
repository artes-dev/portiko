"""Isolated Cloud Drives tests. Never use the desktop's services or credentials."""

import importlib.util
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location(
    "cloud", Path(__file__).resolve().parents[1] / "plugins/bundled/cloud-drives.py"
)
cloud = importlib.util.module_from_spec(spec)
spec.loader.exec_module(cloud)


class Drives(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.enter(
            patch.multiple(
                cloud,
                ROOT=self.base / "profiles",
                UNITS=self.base / "units",
                CACHE=self.base / "cache",
                MOUNTS=self.base / "mounts",
            )
        )
        self.enter(
            patch.dict(
                os.environ, XDG_RUNTIME_DIR=temp.name, QT_QPA_PLATFORM="offscreen"
            )
        )
        self.settings = dict(
            name="Team $100 %t",
            remote="work",
            team="shared-id",
            login=True,
            readonly=True,
            cache=7,
            config=str(self.base / "existing.conf"),
        )
        self.drive = cloud.Drive("a" * 32, self.settings)
        self.table = {}
        self.enter(patch.object(cloud, "mounted", return_value=self.table))
        self.run_command = self.enter(patch.object(cloud, "run"))

    def enter(self, mock):
        value = mock.start()
        self.addCleanup(mock.stop)
        return value

    def test_profile(self):
        d = self.drive
        d.config.write_text("private")
        d.save()
        self.run_command.assert_called_with(
            "systemctl", "--user", "enable", d.unit.name, timeout=100
        )
        unit = d.unit.read_text()
        for value in [
            "--read-only",
            "--drive-team-drive",
            "shared-id",
            "7G",
            "Team $100 %%t",
            "Restart=on-failure",
        ]:
            self.assertIn(value, unit)
        self.assertNotIn("private", unit)
        self.assertEqual(d.profile.stat().st_mode & 0o777, 0o600)
        self.assertEqual(cloud.profiles()[0].settings, self.settings)
        d.start()
        self.run_command.assert_called_with(
            "systemctl", "--user", "start", d.unit.name, timeout=100
        )
        d.forget()
        self.assertEqual(d.config.read_text(), "private")
        self.assertFalse(d.unit.exists())
        self.assertFalse(cloud.profiles())

    def test_conflicts(self):
        for name in ["..", "../test", "a/b", "a\nExecStart=x", ""]:
            with self.assertRaises(ValueError):
                cloud.Drive("b" * 32, dict(self.settings, name=name))
        d = self.drive
        self.table[d.folder] = ("fuse.rclone", "External:")
        for op in (d.start, d.save, d.forget):
            with self.assertRaises(RuntimeError):
                op()
        self.table.clear()
        d.folder.mkdir(parents=True)
        (d.folder / "file").touch()
        with self.assertRaises(RuntimeError):
            d.save()
        self.run_command.assert_not_called()

    def test_uploads(self):
        d = self.drive
        self.table[d.folder] = ("fuse.rclone", d.device)
        disk = dict(uploadsInProgress=0, uploadsQueued=0, erroredFiles=0)
        for key in disk:
            self.run_command.return_value = json.dumps(dict(diskCache={**disk, key: 1}))
            with self.assertRaisesRegex(RuntimeError, "Uploads"):
                d.stop()
        self.assertTrue(
            all(c.args[0] == "rclone" for c in self.run_command.call_args_list)
        )
        self.run_command.return_value = json.dumps(dict(diskCache=disk))
        d.stop()
        self.run_command.assert_any_call("fusermount3", "-u", "--", d.folder)

    def test_import(self):
        self.run_command.return_value = json.dumps(
            [
                dict(name="one", source="file", type="drive"),
                dict(name="two", source="file", type="s3"),
                dict(name="three", source="environment", type="drive"),
            ]
        )
        self.assertEqual(cloud.remotes("test.conf"), ["one"])

    def test_manager(self):
        try:
            from PyQt6 import QtCore as C, QtWidgets as W
        except ImportError:
            self.skipTest("optional PyQt6 dependency")
        app = W.QApplication.instance() or W.QApplication([])
        cloud.ROOT.mkdir()
        fake = self.base / "rclone"
        fake.write_text("""#!/usr/bin/env python3
import sys,pathlib
assert sys.argv[1:5]==['config','create','google','drive']
assert 'drive.readonly' in sys.argv
pathlib.Path(sys.argv[sys.argv.index('--config')+1]).write_text('simulated')
""")
        fake.chmod(0o700)
        self.enter(
            patch.dict(os.environ, PATH=str(self.base) + ":" + os.environ["PATH"])
        )
        self.enter(patch.object(cloud, "prerequisites"))
        manager = cloud.gui()()
        manager.show()
        self.assertFalse(manager.toggle.isEnabled())

        def fill():
            form = app.activeModalWidget()
            for box in form.findChildren(W.QCheckBox):
                if box.text() == "Read only":
                    box.setChecked(True)
            form.accept()

        C.QTimer.singleShot(0, fill)
        manager.edit()
        manager.refresh()
        d = manager.current()
        self.assertTrue(d.settings["limited"])
        self.assertEqual(d.private.read_text(), "simulated")
        self.assertTrue(manager.toggle.isEnabled())
        self.table[d.folder] = ("fuse.rclone", d.device)
        manager.refresh()
        self.assertEqual(manager.toggle.text(), "Unmount")
        self.assertFalse(manager.remove.isEnabled())
        manager.close()


if __name__ == "__main__":
    unittest.main()

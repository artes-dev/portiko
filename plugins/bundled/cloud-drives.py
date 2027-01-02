#!/usr/bin/env python3
"""Portiko Cloud Drives. Only explicitly added profiles get a user service."""

import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import uuid

CONFIG = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
ROOT = CONFIG / "portiko/cloud-drives"
UNITS = CONFIG / "systemd/user"
MOUNTS = Path.home() / "Cloud Drives"
CACHE = (
    Path(os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache")
    / "portiko/cloud-drives"
)
INSTALL = """Install rclone, FUSE 3 and PyQt6 from your distribution's package manager, then reopen Cloud Drives.
CachyOS / Arch: sudo pacman -S rclone fuse3 python-pyqt6
Debian / Ubuntu: sudo apt install rclone fuse3 python3-pyqt6
Fedora: sudo dnf install rclone fuse3 python3-qt6
A systemd user session and access to /dev/fuse are required."""


def run(*args, timeout=30):
    # Never forward OAuth output, config contents or remote diagnostics to Portiko.
    try:
        return subprocess.run(
            args,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.PIPE,
            stderr=subprocess.DEVNULL,
            timeout=timeout,
            check=True,
            text=True,
        ).stdout
    except subprocess.TimeoutExpired:
        raise RuntimeError(
            f"{args[0]} timed out. Check your connection and try again."
        ) from None
    except subprocess.CalledProcessError:
        raise RuntimeError(
            f"{args[0]} failed. Check your session and drive configuration."
        ) from None


def remotes(config):
    rows = json.loads(
        run(
            "rclone",
            "listremotes",
            "--json",
            "--ask-password=false",
            "--config",
            config,
        )
    )
    return [r["name"] for r in rows if r["type"] == "drive" and r["source"] == "file"]


def mounted(snapshot=None):
    if snapshot is None:
        snapshot = Path("/proc/self/mountinfo").read_text(errors="replace")
    result = {}
    for line in snapshot.splitlines():
        left, right = line.split(" - ", 1)
        folder = re.sub(r"\\([0-7]{3})", lambda m: chr(int(m[1], 8)), left.split()[4])
        result[Path(folder)] = tuple(right.split()[:2])
    return result


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True, mode=0o700)
    with tempfile.NamedTemporaryFile(dir=path.parent, mode="w", delete=False) as f:
        f.write(data)
    os.replace(f.name, path)


def quoted(value):
    value = str(value)
    if not value.isprintable():
        raise ValueError("Invalid character in drive settings.")
    return (
        '"' + value.replace("\\", "\\\\").replace('"', '\\"').replace("%", "%%") + '"'
    )


class Drive:
    def __init__(self, key, settings):
        if not re.fullmatch("[a-f0-9]{32}", key):
            raise ValueError("Invalid drive identifier.")
        self.key = key
        self.settings = settings
        self.name = settings["name"]
        if (
            not self.name.isprintable()
            or self.name.startswith(".")
            or "/" in self.name
            or not self.name.strip()
            or len(self.name) > 64
        ):
            raise ValueError(
                "Choose a drive name of 1–64 characters without slashes or leading dots."
            )
        self.folder = MOUNTS / self.name
        self.device = "portiko-" + key
        self.unit = UNITS / (self.device + ".service")
        self.profile = ROOT / (key + ".json")
        self.private = ROOT / (key + ".conf")
        self.config = Path(settings.get("config") or self.private)

    def ctl(self, verb):
        try:
            run("systemctl", "--user", verb, self.unit.name, timeout=100)
        except RuntimeError:
            raise RuntimeError(
                f"Could not {verb} {self.name}. Check your connection and the systemd user journal for {self.unit.name}."
            ) from None

    def state(self, table):
        if self.folder not in table:
            return "Unmounted"
        return (
            "Mounted"
            if table[self.folder] == ("fuse.rclone", self.device)
            else "In use elsewhere"
        )

    def service(self):
        s = self.settings
        remote = s["remote"]
        if remote.startswith("-") or ":" in remote or not remote:
            raise ValueError("Unsupported remote name.")
        args = [
            shutil.which("rclone") or "rclone",
            "mount",
            remote + ":",
            self.folder,
            "--config",
            self.config,
            "--ask-password=false",
            "--devname",
            self.device,
            "--cache-dir",
            CACHE / self.key,
            "--vfs-cache-mode",
            "full",
            "--vfs-cache-max-size",
            str(int(s["cache"])) + "G",
            "--umask",
            "077",
            "--rc",
        ]
        if s["readonly"]:
            args.append("--read-only")
        if s["team"]:
            args.extend(
                ["--drive-team-drive", s["team"], "--drive-root-folder-id", s["team"]]
            )
        # The systemd ':' prefix disables variable expansion. Only the literal
        # runtime directory specifier below should undergo substitution.
        command = " ".join(map(quoted, args))
        return f"""[Unit]
Description=Portiko Google Drive
StartLimitIntervalSec=0

[Service]
Type=notify
UMask=0077
RuntimeDirectory={self.device}
RuntimeDirectoryMode=0700
ExecStart=:{command} --rc-addr=unix://%t/{self.device}/rc
Restart=on-failure
RestartSec=30
TimeoutStartSec=75

[Install]
WantedBy=default.target
"""

    def save(self):
        if self.state(mounted()) != "Unmounted":
            raise RuntimeError("Unmount this drive before changing it.")
        if MOUNTS.is_symlink() or self.folder.is_symlink():
            raise RuntimeError("Choose a mount folder without symbolic links.")
        self.folder.mkdir(mode=0o700, parents=True, exist_ok=True)
        if any(self.folder.iterdir()):
            raise RuntimeError(
                "That folder is not empty. Choose a different drive name."
            )
        unit = self.service()
        write(self.profile, json.dumps(self.settings))
        write(self.unit, unit)
        run("systemctl", "--user", "daemon-reload")
        self.ctl("enable" if self.settings["login"] else "disable")

    def start(self):
        if self.state(mounted()) != "Unmounted":
            raise RuntimeError("This folder is already mounted.")
        try:
            self.ctl("start")
        except RuntimeError:
            # Do not leave a manual mount retrying after reporting failure.
            if self.state(mounted()) == "Unmounted":
                self.ctl("stop")
            raise

    def stop(self):
        if self.state(mounted()) == "Mounted":
            socket = Path(os.environ["XDG_RUNTIME_DIR"]) / self.device / "rc"
            stats = json.loads(
                run("rclone", "rc", "--unix-socket", socket, "vfs/stats")
            )
            disk = stats["diskCache"]
            if any(
                disk[k] for k in ("uploadsInProgress", "uploadsQueued", "erroredFiles")
            ):
                raise RuntimeError(
                    "Uploads are pending or failed. Wait for them to finish before unmounting."
                )
            if self.state(mounted()) != "Mounted":
                raise RuntimeError("The mount changed. Refresh and try again.")
            run("fusermount3", "-u", "--", self.folder)
        self.ctl("stop")

    def forget(self):
        if self.state(mounted()) != "Unmounted":
            raise RuntimeError("Unmount this drive first.")
        self.ctl("disable")
        self.ctl("stop")
        self.unit.unlink(missing_ok=True)
        self.profile.unlink()
        self.private.unlink(missing_ok=True)
        run("systemctl", "--user", "daemon-reload")


def profiles():
    return [
        Drive(p.stem, json.loads(p.read_text())) for p in sorted(ROOT.glob("*.json"))
    ]


def prerequisites():
    if not all(shutil.which(tool) for tool in ("rclone", "fusermount3", "systemctl")):
        raise RuntimeError(INSTALL)
    if not os.access("/dev/fuse", os.R_OK | os.W_OK):
        raise RuntimeError("Cannot access /dev/fuse.\n" + INSTALL)
    if not os.environ.get("XDG_RUNTIME_DIR"):
        raise RuntimeError("Sign in to a desktop with a systemd user session.")
    run("systemctl", "--user", "show", "--property=Version", timeout=5)


def gui():
    from PyQt6 import QtWidgets as W, QtCore as C

    class Task(C.QThread):
        def run(self):
            try:
                self.value = self.operation()
            except Exception as exc:
                self.error = exc

    class Manager(W.QDialog):
        def __init__(self):
            super().__init__()
            self.setWindowTitle("Cloud Drives · Portiko")
            self.resize(660, 365)
            layout = W.QVBoxLayout(self)
            layout.setContentsMargins(20, 20, 20, 20)
            layout.setSpacing(12)
            layout.addWidget(W.QLabel("<h2>Google Drive</h2>"))
            layout.addWidget(W.QLabel("Mounted drives appear under Remote in Portiko."))
            self.list = W.QTreeWidget()
            self.list.setRootIsDecorated(False)
            self.list.setHeaderLabels(["Drive", "Status", "Access", "At login"])
            self.list.header().setSectionResizeMode(0, W.QHeaderView.ResizeMode.Stretch)
            self.list.setColumnWidth(1, 150)
            layout.addWidget(self.list)
            self.note = W.QLabel()
            self.note.setTextFormat(C.Qt.TextFormat.PlainText)
            self.note.setWordWrap(True)
            layout.addWidget(self.note)
            row = W.QHBoxLayout()
            layout.addLayout(row)

            def button(label, fn):
                b = W.QPushButton(label)
                b.setAutoDefault(False)
                b.clicked.connect(lambda: self.action(fn))
                row.addWidget(b)
                return b

            button("Add Google Drive…", lambda: self.edit())
            button("Import…", self.import_remote)
            row.addStretch()
            self.modify = button("Settings…", lambda: self.edit(self.current()))
            self.remove = button("Remove…", self.forget)
            self.toggle = button("Mount", self.toggle_drive)
            self.list.currentItemChanged.connect(self.selection)
            self.timer = C.QTimer(self)
            self.timer.timeout.connect(self.refresh)
            self.refresh()
            self.timer.start(2000)

        def action(self, fn):
            self.timer.stop()
            try:
                fn()
            except Exception as exc:
                box = W.QMessageBox(self)
                box.setTextFormat(C.Qt.TextFormat.PlainText)
                box.setWindowTitle("Cloud Drives")
                box.setText(str(exc))
                box.exec()
            finally:
                self.refresh()
                self.timer.start()

        def busy(self, message, operation):
            dialog = W.QProgressDialog(message, "", 0, 0, self)
            dialog.setCancelButton(None)
            dialog.setWindowModality(C.Qt.WindowModality.ApplicationModal)
            dialog.setWindowTitle("Cloud Drives")
            task = Task()
            task.operation = operation
            task.error = None
            loop = C.QEventLoop()
            task.finished.connect(loop.quit)
            dialog.show()
            task.start()
            loop.exec()
            task.wait()
            dialog.close()
            if task.error:
                raise task.error
            return task.value

        def current(self):
            i = self.list.indexOfTopLevelItem(self.list.currentItem())
            return self.drives[i] if i >= 0 else None

        def refresh(self):
            old = self.current()
            self.drives = profiles()
            table = mounted()
            self.list.blockSignals(True)
            self.list.clear()
            selected = 0
            for i, d in enumerate(self.drives):
                s = d.settings
                item = W.QTreeWidgetItem(
                    [
                        d.name,
                        d.state(table),
                        "Read only" if s["readonly"] else "Read/write",
                        "Yes" if s["login"] else "No",
                    ]
                )
                self.list.addTopLevelItem(item)
                if old and d.key == old.key:
                    selected = i
            self.list.setCurrentItem(self.list.topLevelItem(selected))
            self.list.blockSignals(False)
            self.selection()

        def selection(self):
            d = self.current()
            state = d.state(mounted()) if d else ""
            self.modify.setEnabled(state == "Unmounted")
            self.remove.setEnabled(state == "Unmounted")
            self.toggle.setEnabled(state in ("Mounted", "Unmounted"))
            self.toggle.setText("Unmount" if state == "Mounted" else "Mount")
            self.note.setText(
                str(d.folder)
                if d
                else "Add an account in your browser or import a Google Drive from an rclone configuration."
            )

        def toggle_drive(self):
            d = self.current()
            if d.state(mounted()) == "Mounted":
                self.busy("Checking uploads and unmounting…", d.stop)
            else:
                self.busy("Mounting Google Drive…", d.start)

        def forget(self):
            d = self.current()
            if (
                W.QMessageBox.question(
                    self,
                    "Remove drive?",
                    "Remove this login service and its private sign-in, if any? Google files and imported configurations will be kept. Cached data stays on disk.",
                    defaultButton=W.QMessageBox.StandardButton.No,
                )
                == W.QMessageBox.StandardButton.Yes
            ):
                self.busy("Removing drive…", d.forget)

        def import_remote(self):
            prerequisites()
            default = Path(
                run("rclone", "config", "file", "--ask-password=false")
                .strip()
                .splitlines()[-1]
            )
            path, _ = W.QFileDialog.getOpenFileName(
                self, "Choose an rclone configuration", str(default)
            )
            if not path:
                return
            names = self.busy(
                "Looking for Google Drive remotes…", lambda: remotes(path)
            )
            if not names:
                raise RuntimeError(
                    "No Google Drive remotes found. Choose an unencrypted configuration with a drive remote."
                )
            remote, ok = W.QInputDialog.getItem(
                self,
                "Import Google Drive",
                "Reference an existing remote without moving its mount:",
                names,
                0,
                False,
            )
            if ok:
                self.edit(config=path, remote=remote)

        def sign_in(self, d):
            proc = C.QProcess(self)
            proc.setStandardOutputFile(C.QProcess.nullDevice())
            proc.setStandardErrorFile(C.QProcess.nullDevice())
            dialog = W.QProgressDialog(
                "Finish signing in to Google in your browser…", "Cancel", 0, 0, self
            )
            dialog.setWindowTitle("Connect Google Drive")
            proc.finished.connect(dialog.accept)
            proc.start(
                "rclone",
                [
                    "config",
                    "create",
                    "google",
                    "drive",
                    "scope",
                    "drive.readonly" if d.settings["readonly"] else "drive",
                    "config_is_local",
                    "true",
                    "--config",
                    str(d.private),
                    "--no-output",
                ],
            )
            proc.closeWriteChannel()
            if not proc.waitForStarted():
                raise RuntimeError(INSTALL)
            if not dialog.exec():
                proc.kill()
                proc.waitForFinished()
                return False
            if proc.exitCode() != 0 or not d.private.is_file():
                raise RuntimeError(
                    "Google sign-in failed. Check that your browser can open the rclone authorization page and try again."
                )
            return True

        def edit(self, existing=None, config="", remote="google"):
            prerequisites()
            s = (
                existing.settings.copy()
                if existing
                else dict(
                    config=config,
                    remote=remote,
                    team="",
                    readonly=False,
                    login=False,
                    cache=5,
                )
            )
            form = W.QDialog(self)
            form.setWindowTitle(
                "Drive settings" if existing else "Connect Google Drive"
            )
            layout = W.QFormLayout(form)
            name = W.QLineEdit(
                existing.name if existing else (remote if config else "My Drive")
            )
            name.setEnabled(not existing)
            name.setMaxLength(64)
            layout.addRow("Display name", name)
            team = W.QCheckBox("Choose a Shared Drive after sign-in")
            if not existing and not config:
                layout.addRow(team)
            readonly = W.QCheckBox("Read only")
            readonly.setChecked(s["readonly"])
            readonly.setEnabled(not s.get("limited"))
            layout.addRow(readonly)
            login = W.QCheckBox("Mount at login")
            login.setChecked(s["login"])
            layout.addRow(login)
            cache = W.QSpinBox()
            cache.setRange(1, 1024)
            cache.setSuffix(" GiB")
            cache.setValue(s["cache"])
            layout.addRow("Cache target", cache)
            hint = W.QLabel(
                "Changes apply on the next mount."
                if existing
                else (
                    "Uses the existing credentials and permissions. Mounts a separate folder."
                    if config
                    else "Google will ask for Drive access. rclone saves the authorization on this computer."
                )
            )
            hint.setWordWrap(True)
            layout.addRow(hint)
            buttons = W.QDialogButtonBox(
                W.QDialogButtonBox.StandardButton.Ok
                | W.QDialogButtonBox.StandardButton.Cancel
            )
            buttons.button(W.QDialogButtonBox.StandardButton.Ok).setText(
                "Save" if existing else "Import" if config else "Sign in with Google"
            )
            buttons.accepted.connect(form.accept)
            buttons.rejected.connect(form.reject)
            layout.addRow(buttons)
            if not form.exec():
                return
            s.update(
                name=name.text().strip(),
                readonly=readonly.isChecked(),
                login=login.isChecked(),
                cache=cache.value(),
            )
            d = Drive(existing.key if existing else uuid.uuid4().hex, s)
            if any(x.key != d.key and x.name == d.name for x in profiles()):
                raise ValueError("This drive name is already taken.")
            try:
                if not existing and not config:
                    s["limited"] = s["readonly"]
                    if not self.sign_in(d):
                        return
                    if team.isChecked():
                        rows = self.busy(
                            "Loading Shared Drives…",
                            lambda: json.loads(
                                run(
                                    "rclone",
                                    "backend",
                                    "drives",
                                    "google:",
                                    "--config",
                                    d.private,
                                )
                            ),
                        )
                        if not rows:
                            raise RuntimeError(
                                "No Shared Drives available to this account."
                            )
                        labels = [r["name"] + " · " + r["id"] for r in rows]
                        label, ok = W.QInputDialog.getItem(
                            self, "Shared Drives", "Drive", labels, 0, False
                        )
                        if not ok:
                            return
                        s["team"] = rows[labels.index(label)]["id"]
                self.busy("Saving drive…", d.save)
                if not existing:
                    self.busy("Mounting Google Drive…", d.start)
            finally:
                if not existing and not d.profile.exists():
                    d.private.unlink(missing_ok=True)

    return Manager


def main():
    os.umask(0o077)
    try:
        from PyQt6 import QtCore as C, QtWidgets as W
    except ImportError:
        sys.exit(INSTALL)
    if sys.argv[1:2] != ["--manager"]:
        request = json.load(sys.stdin)
        if request.get("version") != 1 or request.get("command") != "cloud-drives":
            sys.exit("Unsupported command")
        manager = [sys.executable, str(Path(__file__).resolve()), "--manager"]
        if re.fullmatch("[a-f0-9]{32}", request.get("drive", "")):
            manager.append(request["drive"])
        subprocess.Popen(
            manager,
            cwd=Path.home(),
            start_new_session=True,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        return
    app = W.QApplication(sys.argv)
    ROOT.mkdir(mode=0o700, parents=True, exist_ok=True)
    lock = C.QLockFile(str(ROOT / "manager.lock"))
    if not lock.tryLock():
        W.QMessageBox.information(None, "Cloud Drives", "Cloud Drives is already open.")
        return
    window = gui()()
    for index, drive in enumerate(window.drives):
        if sys.argv[2:] == [drive.key]:
            window.list.setCurrentItem(window.list.topLevelItem(index))
    window.show()
    app.exec()


if __name__ == "__main__":
    main()

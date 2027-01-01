"""Compare steady-state Portiko window memory on Linux, inside a private Xvfb."""

import argparse
import csv
import os
from pathlib import Path
import shutil
import statistics
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]


def sample(pid):
    # Allow repaints, short-lived scanners and deferred reclamation to finish.
    time.sleep(1)
    process = Path(f"/proc/{pid}")
    if (process / f"task/{pid}/children").read_text().strip():
        raise RuntimeError("Child process still running at sample time")
    values = {}
    for line in (process / "smaps_rollup").read_text().splitlines()[1:]:
        key, value, *_ = line.split()
        values[key] = int(value)
    private = values["Private_Clean:"] + values["Private_Dirty:"]
    return values["Pss:"], private, values["Rss:"]


def xdo(*args):
    return subprocess.check_output(["xdotool", *args], text=True, timeout=15).strip()


def measure(binary, root):
    with tempfile.TemporaryDirectory(dir=root) as tmp:
        config = Path(tmp) / "config/Bloodfile/Bloodfile.conf"
        config.parent.mkdir(parents=True)
        config.write_text("[General]\niconSize=256\ngrid=false\npane=false\n")
        env = dict(os.environ, HOME=tmp, XDG_CONFIG_HOME=tmp + "/config",
                   XDG_CACHE_HOME=tmp + "/cache", XDG_DATA_HOME=tmp + "/data",
                   QT_QPA_PLATFORM="xcb", QT_STYLE_OVERRIDE="Fusion", QT_SCALE_FACTOR="1")
        proc = subprocess.Popen([binary, root / "empty"], env=env)
        try:
            win = xdo("search", "--onlyvisible", "--pid", str(proc.pid),
                      "--sync", "--name", "empty — Portiko").splitlines()[0]
            xdo("windowfocus", win)

            def navigate(folder):
                xdo("key", "ctrl+l")
                xdo("type", "--delay", "1", str(root / folder))
                xdo("key", "Return")
                for _ in range(100):
                    if folder in xdo("getwindowname", win):
                        return
                    time.sleep(0.05)
                raise RuntimeError(f"Could not open {folder}")

            row = {"Startup": sample(proc.pid)}
            navigate("large")
            row["100,000 files"] = sample(proc.pid)
            navigate("empty")
            row["After large folder"] = sample(proc.pid)
            navigate("images")
            xdo("key", "ctrl+2")
            time.sleep(0.4)
            # Page Down can stay on the first row when the footer leaves less
            # than two full rows visible. Traverse a fixed number of rows.
            xdo("key", "Home")
            xdo("key", "--repeat", "38", "--delay", "110", "Down")
            row["Image grid"] = sample(proc.pid)
            if shutil.which("xsel"):
                xdo("key", "ctrl+shift+c")
                selected = subprocess.check_output(["xsel", "-bo"], text=True, timeout=5)
                if selected != str(root / "images" / "0114.png"):
                    raise RuntimeError(f"Expected the same three-column grid at 0114.png, got {selected!r}")
            xdo("key", "ctrl+1")
            row["Back to details"] = sample(proc.pid)
            navigate("empty")
            row["After images"] = sample(proc.pid)
            return row
        finally:
            proc.terminate()
            proc.wait(timeout=5)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binaries", nargs="+", type=Path, help="Portiko executables with adjacent Qt libraries")
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--output", type=Path, help="Write individual samples to CSV in KiB")
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("Specify at least one run")
    # Never direct keyboard input to the logged-in desktop.
    if not os.environ.get("_PORTIKO_MEMORY_XVFB"):
        env = dict(PATH=os.environ["PATH"], LANG="C.UTF-8", DBUS_SESSION_BUS_ADDRESS="disabled",
                   _PORTIKO_MEMORY_XVFB="1")
        os.execvpe("xvfb-run", ["xvfb-run", "-a", "-s", "-screen 0 1440x960x24 -dpi 96",
                               sys.executable, *sys.argv], env)
    results = {exe.resolve(): [] for exe in args.binaries}
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for folder in ("empty", "large", "images"):
            (root / folder).mkdir()
        for i in range(100000):
            (root / "large" / f"2026-12-31_record_{i:06}.txt").touch()
        for i in range(512):
            shutil.copyfile(ROOT / "assets/portiko/portiko-256.png", root / "images" / f"{i:04}.png")
        for i in range(args.runs):
            for exe in list(results)[::(-1)**i]:
                print(f"Run {i+1}/{args.runs}: {exe}", flush=True)
                results[exe].append(measure(exe, root))
    if args.output:
        with args.output.open("w", newline="") as out:
            writer = csv.writer(out, lineterminator="\n")
            writer.writerow(["round", "order", "binary", "task", "pss_kib", "uss_kib", "rss_kib"])
            for i in range(args.runs):
                for order, exe in enumerate(list(results)[::(-1)**i], 1):
                    for task, values in results[exe][i].items():
                        writer.writerow([i + 1, order, list(results).index(exe) + 1, task, *values])
    for exe, runs in results.items():
        print(f"\n{exe}  (median MiB)\n{'Task':22}     PSS      USS      RSS")
        for task in runs[0]:
            columns = zip(*(run[task] for run in runs))
            print(f"{task:22}", *(f"{statistics.median(col) / 1024:8.2f}" for col in columns))


if __name__ == "__main__":
    main()

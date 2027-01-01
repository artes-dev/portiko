"""Time real X11 file-manager windows. Run only via scripts/benchmark.sh."""

import argparse
import csv
import datetime
import json
import os
import platform
import random
import statistics
import subprocess
import time
from pathlib import Path

from PIL import Image
from Xlib import X, XK, display
from Xlib.ext import xtest

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "build/benchmark"
HOME = Path.home()
APPS = {
    "Portiko": [str(ROOT / "build/bloodfile")],
    "Dolphin": ["dolphin", "--new-window", "-geometry", "1280x800"],
}
# Name text in rows 2–5 (row 1 can carry a focus outline), then the count.
# Geometry is deliberately fixed. Check the reference screenshots on each host.
PROBES = {
    "Portiko": ((231, 107, 128, 114), (202, 772, 87, 18)),
    "Dolphin": ((205, 99, 132, 86), (146, 777, 90, 17)),
}
KEYS = {
    "navigate": "Return",
    "back": "Alt_L+Left",
    "forward": "Alt_L+Right",
    "filter": "z",
    "clear": "BackSpace",
    "show_hidden": "Control_L+h",
    "hide_hidden": "Control_L+h",
}
SESSIONS = {
    "Small": ["launch_small", "navigate", "back", "forward"],
    "Large": [
        "launch_large",
        "filter",
        "clear",
        "show_hidden",
        "hide_hidden",
        "reverse_sort",
    ],
}


def create_fixture(small, large):
    # Different prefixes for each state. Shuffle insertion order so a partial
    # initial scan is unlikely to already contain the final first five names.
    paths = [HOME / "Small" / f"summary-{i:05}.txt" for i in range(small)]
    paths += [
        HOME / "Large" / f"{'zulu' if i%100 == 0 else 'sample'}-{i:05}.txt"
        for i in range(large)
    ]
    paths += [HOME / "Large" / f".extra-{i:05}.txt" for i in range(large // 50)]
    random.Random(42).shuffle(paths)
    for folder in SESSIONS:
        (HOME / folder).mkdir()
    for path in paths:
        path.write_bytes(b"0" * 1024)
    for path in paths:
        path.stat()


def configure():
    config = Path(os.environ["XDG_CONFIG_HOME"])
    (config / "Bloodfile").mkdir(exist_ok=True)
    (config / "Bloodfile/Bloodfile.conf").write_text(
        "[General]\ngrid=false\nhidden=false\ndescending=false\nsortColumn=0\npane=false\n"
    )
    (config / "dolphinrc").write_text(
        "[General]\nGlobalViewProps=true\nShowStatusBar=FullWidth\nRememberOpenedTabs=false\n"
    )
    props = Path(os.environ["XDG_DATA_HOME"]) / "dolphin/view_properties/global"
    props.mkdir(parents=True, exist_ok=True)
    (props / ".directory").write_text(
        "[Dolphin]\nViewMode=1\nVersion=202\nPreviewsShown=false\nTimestamp=2026,1,1,0,0,0.000\n"
    )


def metadata(args):
    def run(*command):
        return subprocess.check_output(command, text=True).strip()

    cpu = next(
        line.split(":", 1)[1].strip()
        for line in Path("/proc/cpuinfo").read_text().splitlines()
        if line.startswith("model name")
    )
    return {
        "date": datetime.date.today().isoformat(),
        "commit": run("git", "rev-parse", "HEAD"),
        "portiko": run(APPS["Portiko"][0], "--version"),
        **(
            {"baseline": run("git", "-C", str(args.baseline), "rev-parse", "HEAD")}
            if args.baseline
            else {"dolphin": run("dolphin", "--version")}
        ),
        "qt": run("pkg-config", "--modversion", "Qt6Widgets"),
        "os": platform.freedesktop_os_release()["PRETTY_NAME"],
        "kernel": platform.release(),
        "cpu": cpu,
        "ram_gib": round(
            os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_PHYS_PAGES") / 2**30
        ),
        "filesystem": run("findmnt", "-n", "-o", "FSTYPE", "-T", str(HOME)),
        "runs": args.runs,
        "small": args.small,
        "large": args.large,
        "hidden": args.large // 50,
        "matches": (args.large + 99) // 100,
    }


def pixels(win, rect):
    return win.get_image(*rect, X.ZPixmap, 0xFFFFFFFF).data


def filename_region(app):
    x, y, w, h = PROBES[app][0]
    # Dolphin sometimes leaves a 15 px gap above its header. Keep the exact
    # reference and allow it to move vertically by less than one row.
    margin = 18 if app == "Dolphin" else 0
    return x, y - margin, w, h + 2 * margin


def matches_rows(region, reference, width):
    if len(region) == len(reference):
        return region == reference
    pos = region.find(reference)
    return pos >= 0 and pos % (width * 4) == 0


def capture(win, path):
    g = win.get_geometry()
    if (g.width, g.height) != (1280, 800):
        raise RuntimeError(f"Unexpected window geometry {g.width}x{g.height}")
    data = pixels(win, (0, 0, g.width, g.height))
    Image.frombytes("RGB", (g.width, g.height), data, "raw", "BGRX").save(path)


class Desktop:
    def __init__(self):
        self.d = display.Display()
        self.root = self.d.screen().root
        self.refs = {}

    def key(self, chord):
        codes = [
            self.d.keysym_to_keycode(XK.string_to_keysym(k)) for k in chord.split("+")
        ]
        if not all(codes):
            raise ValueError(f"Invalid X key in {chord}")
        for code in codes:
            xtest.fake_input(self.d, X.KeyPress, code)
        for code in reversed(codes):
            xtest.fake_input(self.d, X.KeyRelease, code)
        self.d.flush()

    def window(self, app, proc, start):
        pid = self.d.intern_atom("_NET_WM_PID")
        while time.perf_counter() - start < 10:
            if proc.poll() is not None:
                raise RuntimeError(f"{app} exited with {proc.returncode}")
            for win in self.root.query_tree().children:
                if (
                    win.get_attributes().map_state != X.IsViewable
                    or win.get_geometry().width < 500
                ):
                    continue
                prop = win.get_full_property(pid, X.AnyPropertyType)
                if prop and prop.value[0] == proc.pid:
                    return win
            time.sleep(0.001)
        raise RuntimeError(f"{app} window not found")

    def trigger(self, app, task):
        # Focus and typing the destination are setup, outside the measured interval.
        if task == "navigate":
            self.key("Control_L+l")
            time.sleep(0.10)
            subprocess.run(
                ["xdotool", "type", "--delay", "1", "--", str(HOME / "Large")],
                check=True,
            )
            time.sleep(0.25)
        elif task == "filter":
            self.key("Control_L+f" if app != "Dolphin" else "Control_L+i")
            time.sleep(0.25)
        elif task == "show_hidden":
            self.key("Escape")
            time.sleep(0.25)
        elif task == "reverse_sort":
            x, y = (251, 60) if app != "Dolphin" else (223, 68)
            xtest.fake_input(self.d, X.MotionNotify, x=x, y=y)
            self.d.sync()
            time.sleep(0.10)
            start = time.perf_counter()
            xtest.fake_input(self.d, X.ButtonPress, 1)
            xtest.fake_input(self.d, X.ButtonRelease, 1)
            self.d.flush()
            return start
        start = time.perf_counter()
        self.key(KEYS[task])
        return start

    def observe(self, app, task, win, start, warm, before):
        key = (app, task)
        names, count = PROBES[app]
        if warm:
            time.sleep(1)
            capture(win, OUT / f"{app}-{task}.png")
            refs = self.refs[key] = (pixels(win, names), pixels(win, count))
            if any(len(set(buf)) < 8 for buf in refs):
                raise RuntimeError(f"Blank reference for {key}")
        rows, status = self.refs[key]
        region = filename_region(app)
        if before is not None and matches_rows(before, rows, names[2]):
            raise RuntimeError(
                f"No name change for {key}. Check the screenshot coordinates."
            )
        # These are different user-visible milestones. A status bar may be
        # debounced long after the requested filenames are already visible.
        visible = None
        while time.perf_counter() - start < 8:
            if matches_rows(pixels(win, region), rows, names[2]):
                if visible is None:
                    visible = time.perf_counter()
                if pixels(win, count) == status:
                    return round(1000 * (visible - start), 3), round(
                        1000 * (time.perf_counter() - start), 3
                    )
            time.sleep(0.001)
        capture(win, OUT / f"{app}-{task}-timeout.png")
        raise RuntimeError(f"{key} failed to match. Inspect {OUT}.")

    def session(self, app, folder, tasks, warm, memory=False):
        configure()
        xtest.fake_input(self.d, X.MotionNotify, x=1420, y=910)
        self.d.sync()
        start = time.perf_counter()
        proc = subprocess.Popen(
            APPS[app] + [str(HOME / folder)], stdout=subprocess.DEVNULL
        )
        results = {}
        try:
            win = self.window(app, proc, start)
            if memory and warm and folder == "Huge":
                time.sleep(5)  # allow a full 100,000-file reference listing
            for i, task in enumerate(tasks):
                before = None
                if i:
                    before = pixels(win, filename_region(app))
                    start = self.trigger(app, task)
                results[task] = self.observe(app, task, win, start, warm, before)
                if memory and not warm:
                    from memory import sample
                    usage = sample(proc.pid)
                    names, count = PROBES[app]
                    rows, status = self.refs[app, task]
                    if (not matches_rows(pixels(win, filename_region(app)), rows, names[2])
                            or pixels(win, count) != status):
                        raise RuntimeError(f"Unstable listing during memory sample for {app} {task}")
                    return usage
                if not i:
                    win.set_input_focus(X.RevertToParent, X.CurrentTime)
                    self.d.sync()
                time.sleep(0.15)
            return results
        finally:
            if proc.poll() is None:
                proc.terminate()
            proc.wait(timeout=5)
            time.sleep(0.12)


class ImmediateFilter(Desktop):
    """Include focus acquisition and the first key in one timed action."""

    def trigger(self, app, task):
        if task != "filter":
            raise ValueError(task)
        start = time.perf_counter()
        self.key("Control_L+f")
        self.key(KEYS[task])
        return start


def immediate_filter(runs):
    desktop = ImmediateFilter()
    tasks = ["launch_large", "filter"]
    for app in APPS:
        desktop.session(app, "Large", tasks, True)
    for task in tasks:
        if desktop.refs["Portiko", task] != desktop.refs["Baseline", task]:
            raise RuntimeError(f"Different names or counts between builds for {task}")
    with (OUT / "immediate.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["round", "order", "app", "task", "names_ms", "ready_ms"])
        for i in range(runs):
            for pos, app in enumerate(list(APPS)[:: 1 if i % 2 == 0 else -1], 1):
                sample = desktop.session(app, "Large", tasks, False)
                writer.writerow([i + 1, pos, app, "filter", *sample["filter"]])
    print(f"Wrote {runs} pairs to {OUT / 'immediate.csv'}")


def memory_pairs(host):
    """Measure settled window processes in separate runs from the latency study."""
    folders = {"Small": host["small"], "Large": host["large"], "Huge": 100000}
    huge = HOME / "Huge"
    huge.mkdir()
    order = list(range(folders["Huge"]))
    random.Random(42).shuffle(order)
    for i in order:
        (huge / f"document-{i:05}.txt").write_bytes(b"0" * 1024)
    desktop = Desktop()

    def measure(app, folder, warm):
        return desktop.session(app, folder, ["memory_" + folder], warm, memory=True)

    for app in APPS:
        for folder in folders:
            measure(app, folder, True)
        if len({desktop.refs[app, "memory_" + name][1] for name in folders}) != len(folders):
            raise RuntimeError(f"{app} did not display distinct counts")
    samples = []
    for n in range(1, host["runs"] + 1):
        for folder, count in folders.items():
            for position, app in enumerate(list(APPS)[::1 if n % 2 else -1], 1):
                pss, uss, rss = measure(app, folder, False)
                print(n, app, count, pss, uss, rss)
                samples.append(dict(round=n, order=position, app=app, count=count,
                                    pss_kib=pss, uss_kib=uss, rss_kib=rss))
    (OUT / "memory.json").write_text(json.dumps(dict(environment=host, samples=samples), indent=2) + "\n")


def main():
    global OUT
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("small", type=int, nargs="?", default=100)
    parser.add_argument("large", type=int, nargs="?", default=10000)
    parser.add_argument("--runs", type=int, default=12)
    parser.add_argument("--memory", action="store_true",
                        help="Compare settled main-process memory at three folder sizes")
    parser.add_argument(
        "--immediate-filter",
        action="store_true",
        help="Only time Ctrl+F immediately followed by the first key (requires --baseline)",
    )
    parser.add_argument(
        "--baseline",
        type=Path,
        help="Compare with a built Portiko checkout in place of Dolphin",
    )
    args = parser.parse_args()
    if args.memory and (args.baseline or args.immediate_filter or args.large >= 100000):
        parser.error("--memory needs two different applications and a large folder below 100,000 files")
    if args.immediate_filter and not args.baseline:
        parser.error("--immediate-filter needs two Portiko builds")
    if args.baseline:
        binary = args.baseline.resolve() / "build/bloodfile"
        if not binary.is_file():
            parser.error(f"Build the baseline first. Missing {binary}")
        del APPS["Dolphin"]
        APPS["Baseline"] = [str(binary)]
        PROBES["Baseline"] = PROBES["Portiko"]
        OUT = OUT / "comparison"
        OUT.mkdir(exist_ok=True)
    if not HOME.name.startswith("portiko-bench-") or HOME != Path(
        os.environ.get("GIT_CEILING_DIRECTORIES", "")
    ):
        parser.error("Use scripts/benchmark.sh for an isolated desktop")
    if not 10 <= args.small < args.large or args.large < 1000 or args.runs < 1:
        parser.error("Need 10 <= small < large, large >= 1000 and runs >= 1")
    host = metadata(args)
    create_fixture(args.small, args.large)
    if args.memory:
        memory_pairs(host)
        return
    if args.immediate_filter:
        OUT = OUT / "immediate"
        OUT.mkdir(exist_ok=True)
        (OUT / "environment.json").write_text(json.dumps(host, indent=2) + "\n")
        immediate_filter(args.runs)
        return
    desktop = Desktop()
    print("Warming up and recording reference images")
    for app in APPS:
        for folder, tasks in SESSIONS.items():
            desktop.session(app, folder, tasks, True)
            print(app, folder, "ready")
        # The active-window palette can differ. Compare counts across arrivals.
        for a, b in [
            ("launch_small", "back"),
            ("launch_large", "navigate"),
            ("navigate", "forward"),
        ]:
            if desktop.refs[app, a][1] != desktop.refs[app, b][1]:
                raise RuntimeError(f"{app} calibration mismatch between {a} and {b}")
        for step in ("clear", "hide_hidden", "reverse_sort"):
            if desktop.refs[app, step][1] != desktop.refs[app, "launch_large"][1]:
                raise RuntimeError(f"{app} changed the expected count after {step}")
        for step in ("launch_small", "filter", "show_hidden"):
            if desktop.refs[app, step][1] == desktop.refs[app, "launch_large"][1]:
                raise RuntimeError(f"{app} did not change the count for {step}")
    if args.baseline:
        for tasks in SESSIONS.values():
            for task in tasks:
                if (
                    desktop.refs["Portiko", task][1]
                    != desktop.refs["Baseline", task][1]
                ):
                    raise RuntimeError(
                        f"Different item counts between builds for {task}"
                    )
    (OUT / "environment.json").write_text(json.dumps(host, indent=2) + "\n")
    all_rows = []
    with (OUT / "samples.csv").open("w", newline="") as stream:
        writer = csv.writer(stream, lineterminator="\n")
        writer.writerow(["round", "order", "app", "task", "names_ms", "ready_ms"])
        for i in range(args.runs):
            order = list(APPS)[:: 1 if i % 2 == 0 else -1]
            for folder, tasks in SESSIONS.items():
                for pos, app in enumerate(order, 1):
                    result = desktop.session(app, folder, tasks, False)
                    for task, (names, ready) in result.items():
                        row = [i + 1, pos, app, task, names, ready]
                        writer.writerow(row)
                        all_rows.append(row)
                    stream.flush()
                    print(
                        i + 1,
                        app,
                        " ".join(
                            f"{k}={a:.1f}/{b:.1f}" for k, (a, b) in result.items()
                        ),
                    )
    print("Median milliseconds (filenames / filenames and count)")
    for tasks in SESSIONS.values():
        for task in tasks:
            summary = []
            for app in APPS:
                rows = [row for row in all_rows if row[2:4] == [app, task]]
                visible, ready = (
                    statistics.median(row[i] for row in rows) for i in (4, 5)
                )
                summary.append(f"{app} {visible:.1f}/{ready:.1f}")
            print(task, *summary)


if __name__ == "__main__":
    main()

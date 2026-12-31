"""Fresh desktop processes, warm filesystem. Run via scripts/benchmark.sh."""

import os
import statistics
import subprocess
import tempfile
import time
import sys
from pathlib import Path
from Xlib import X, display
from PIL import Image

root = Path(__file__).resolve().parents[1]
x = display.Display().screen().root
apps = {
    "Portiko": [str(root / "build/bloodfile")],
    "Dolphin": ["dolphin", "--new-window"],
}


# Capture the final rendered item-count label rather than a blank mapped window.
# Both applications use the same Xvfb and a clean config, fixed at 96dpi.
def sample(title, folder, target=None):
    start = time.perf_counter()
    p = subprocess.Popen(
        apps[title] + [str(folder)],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    try:
        win = None
        while time.perf_counter() - start < 8:
            if p.poll() is not None:
                raise RuntimeError(f"{title} exited {p.returncode}")
            if win is None:
                for w in x.query_tree().children:
                    try:
                        if (
                            w.get_attributes().map_state == X.IsViewable
                            and (w.get_wm_class() or [""])[-1].lower() == Path(apps[title][0]).name.lower()
                            and w.get_geometry().width > 500
                        ):
                            win = w
                            break
                    except Exception:
                        pass
            if win is not None:
                if target is None:
                    time.sleep(1.0)
                g = win.get_geometry()
                left, bottom = (216, 25) if title == "Portiko" else (204, 25)
                if target is None:
                    data = win.get_image(
                        0, 0, g.width, g.height, X.ZPixmap, 0xFFFFFFFF
                    ).data
                    Image.frombytes(
                        "RGB", (g.width, g.height), data, "raw", "BGRX"
                    ).save(root / "build" / f"{title}-benchmark.png")
                buf = win.get_image(
                    left, g.height - bottom, 94, 16, X.ZPixmap, 0xFFFFFFFF
                ).data
                if target is None:
                    if len(set(buf)) < 8:
                        raise RuntimeError("Blank reference. Check screenshots.")
                    return buf
                if buf == target:
                    return round(1000 * (time.perf_counter() - start), 1)
            time.sleep(0.002)
        raise RuntimeError(f"{title} status not found")
    finally:
        p.terminate()
        p.wait(timeout=5)
        time.sleep(0.13)


for count in map(int, sys.argv[1:] or [100, 10000]):
    with tempfile.TemporaryDirectory(
        prefix="bf-bench-", dir=os.getenv("BF_BENCH_DIR")
    ) as d:
        folder = Path(d)
        for idx in range(count):
            (folder / f"readme-{idx:05d}.txt").touch()
        print(count, "files", flush=True)
        labels = {name: sample(name, folder) for name in apps}
        times = {name: [] for name in apps}
        for i in range(7):
            for name in list(apps)[:: (1 if i % 2 == 0 else -1)]:
                times[name].append(sample(name, folder, labels[name]))
        for name, values in times.items():
            print(name, values, "median", statistics.median(values), "ms", flush=True)

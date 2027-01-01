#!/usr/bin/env python3
"""Measure a separate instrumented build without touching user settings or files."""
import argparse
import json
import os
from pathlib import Path
import platform
import statistics
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
BINARY = ROOT / "build/gpu-test/portiko"


def run(folder, home, api, synthetic, binary=BINARY):
    env = dict(os.environ, HOME=str(home), XDG_DATA_HOME=str(home / "data"),
               XDG_CONFIG_HOME=str(home / "config"), XDG_CACHE_HOME=str(home / "cache"),
               PORTIKO_BACKEND=api, PORTIKO_EXPECT="1000000" if synthetic else "10000")
    env.pop("PORTIKO_CAPTURE", None)
    if synthetic:
        env["PORTIKO_SYNTHETIC"] = "1"
        folder = home / "Empty"
        folder.mkdir(exist_ok=True)
    else:
        env.pop("PORTIKO_SYNTHETIC", None)
    env["PORTIKO_START_NS"] = str(time.monotonic_ns())
    raw = subprocess.check_output([binary, "--gpu", folder], env=env, timeout=45)
    result = json.loads(raw)
    if (result["backend"].lower() != api or result["frames"] != 120
            or result["scrollPx"] < 4300 or result["count"] != int(env["PORTIKO_EXPECT"])
            or not 1 <= result["delegates"] <= 200):
        raise RuntimeError(f"Invalid run: {result}")
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--runs", default=5, type=int)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--backends", nargs="+", choices=["vulkan", "opengl", "software"],
                        default=["vulkan", "opengl", "software"])
    args = parser.parse_args()
    if args.runs < 1:
        parser.error("Use at least one run")
    report = {"kernel": platform.release(), "arch": platform.machine(),
              "platform": os.environ.get("QT_QPA_PLATFORM", "default"),
              "qt": subprocess.check_output(["pkg-config", "--modversion", "Qt6Quick"], text=True).strip(),
              "samples": []}
    with tempfile.TemporaryDirectory(prefix="portiko-quick-") as tmp:
        home = Path(tmp)
        folder = home / "Files"
        folder.mkdir()
        for i in range(10000):
            (folder / f"item-{i:05d}.txt").touch()
        for api in args.backends:
            run(folder, home, api, False)  # warm the disk, shader and QML caches
        for i in range(args.runs):
            for synthetic in (False, True):
                for api in (args.backends if i % 2 == 0 else reversed(args.backends)):
                    sample = run(folder, home, api, synthetic)
                    print(json.dumps(sample), flush=True)
                    report["samples"].append(sample)
    for synthetic in (False, True):
        for api in args.backends:
            group = [s for s in report["samples"] if s["synthetic"] == synthetic
                     and s["backend"].lower() == api]
            print(api, group[0]["count"], {k: round(statistics.median(s[k] for s in group), 3)
                                          for k in group[0] if k not in ("backend", "synthetic")})
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + "\n")


if __name__ == "__main__":
    main()

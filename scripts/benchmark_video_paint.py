"""Measure video paint time or OpenGL event latency under benchmark_wayland.sh."""

import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

import benchmark_rendering as media


def build_probe(tree, output):
    flags = media.run(["pkg-config", "--cflags", "mpv"])
    qt = media.run(["pkg-config", "--cflags", "--libs", "Qt6Widgets", "Qt6OpenGLWidgets",
                    "Qt6Svg", "Qt6Concurrent", "Qt6DBus"])
    subprocess.run(["g++", "-O2", "-std=c++20", "-fPIC", "-fvisibility=hidden",
                    "-DPORTIKO_PAINT_DIAGNOSTIC", "-I", tree, media.ROOT / "tests/render_benchmark.cpp",
                    tree / "build/brand.cpp", "-o", output, *shlex.split(flags), *shlex.split(qt)],
                   check=True)


def trial(tree, probe, folder, mode, fullscreen):
    env = dict(os.environ, PORTIKO_GPU=mode, QT_STYLE_OVERRIDE="Fusion")
    env.pop("PORTIKO_PROBE_FULLSCREEN", None)
    if fullscreen:
        env["PORTIKO_PROBE_FULLSCREEN"] = "1"
    row = json.loads(media.run([probe, "--bench", "video", folder], cwd=tree, env=env))
    renderer = "OpenGL" if mode == "video" else "raster"
    if row["renderer"] != renderer or row["wall_ms"] < 4800 or row["paints"] < 2:
        raise RuntimeError(f"Incomplete {renderer} playback {row}")
    if mode == "video" and row["events"] != 240:
        raise RuntimeError("Incomplete dispatch samples")
    return row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--gl-events", action="store_true",
                        help="Post 240 events during each of six paired OpenGL playback trials")
    args = parser.parse_args()
    if os.getenv("QT_QPA_PLATFORM") != "wayland" or not os.getenv("WAYLAND_DISPLAY", "").startswith("portiko-bench-"):
        parser.error("Run inside scripts/benchmark_wayland.sh")
    trees = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    data = {"samples": [], "commits": {}}
    with tempfile.TemporaryDirectory(prefix="portiko-video-") as root:
        tmp = Path(root)
        for name, tree in trees.items():
            data["commits"][name] = media.run(["git", "rev-parse", "HEAD"], cwd=tree)
            build_probe(tree, tmp / name)
        folder = tmp / "media"
        folder.mkdir()
        media.fixtures(folder)
        cases = [("video", False)] if args.gl_events else [("off", False), ("auto", False), ("auto", True)]
        for i in range(7 if args.gl_events else 4):
            for mode, fullscreen in cases:
                frames = set()
                order = list(trees) if i % 2 else list(reversed(trees))
                for pos, name in enumerate(order, 1):
                    row = trial(trees[name], tmp / name, folder, mode, fullscreen)
                    frames.add((row["width"], row["height"], row["rgb"]))
                    key = "dispatch_p95_ms" if args.gl_events else "gui_paint_p95_ms"
                    print(i, mode, fullscreen, name, row["paints"], key, row[key], flush=True)
                    if i:
                        data["samples"].append(dict(row, round=i, order=pos, build=name,
                                                    mode=mode, fullscreen=fullscreen))
                if len(frames) != 1:
                    raise RuntimeError(f"Different initial frames for {mode}, fullscreen={fullscreen}")
    args.output.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()

"""Alternate two built Portiko checkouts on identical Qt Quick and media workloads."""
import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import tempfile

import benchmark_quick as quick
import benchmark_rendering as media


def trials(suite, tmp, checkouts, rounds, focused=False):
    if suite == "tails":
        # Independently repeat the two noisy p95 workloads. Keep their
        # samples separate from the full suites, even on a faster run.
        for sub in ("rendering", "quick"):
            (tmp / sub).mkdir()
            if sub == "rendering":
                os.environ["QT_STYLE_OVERRIDE"] = "Fusion"
            else:
                os.environ.pop("QT_STYLE_OVERRIDE", None)
            yield from trials(sub, tmp / sub, checkouts, rounds, focused=True)
        return

    folders = {}
    for label in checkouts:
        folders[label] = tmp / label
        folders[label].mkdir()
    files = tmp / "Files"
    files.mkdir()
    if suite == "quick":
        for i in range(10000):
            (files / f"item-{i:05d}.txt").touch()
        modes = ["vulkan"] if focused else ["vulkan", "opengl", "software"]
        tasks = {"files": modes, "synthetic": modes}
    elif suite == "resize":
        media.fixtures(files)
        tasks = {"image": media.TASKS["image"]}
    elif suite in ("playback", "previews"):
        # An isolated repeat checks OpenGL frame delivery. After a decoder
        # change retest every playback mode, including software and fallback.
        media.fixtures(files)
        tasks = {"video": ["video"] if suite == "playback" else media.TASKS["video"]}
    else:
        media.fixtures(files)
        # The published grid fixture uses 80 hard links to one photo. Also
        # measure 80 independent files containing the same encoded bytes.
        copies = tmp / "Copies"
        copies.mkdir()
        for source in files.iterdir():
            shutil.copyfile(source, copies / source.name)
        tasks = {**media.TASKS, "copies": media.TASKS["grid"], "jpeg": ["qt"]}
        if suite in ("thumbnails", "media"):
            # Repeat both grids, including the hard-link control and the
            # independent, uncached JPEG decoder test. Also scroll different
            # frames of the same clip so copy reuse cannot mask a slowdown.
            unique = tmp / "Distinct"
            unique.mkdir()
            media.run(media.FFMPEG + ["-v", "error", "-threads", "2", "-i", files / "clip.mp4",
                                     "-frames:v", "81", "-c:v", "mjpeg", "-pix_fmt", "yuvj420p",
                                     "-q:v", "2", "-threads", "2", unique / "grid-%02d.jpg"])
            images = list(unique.glob("*.jpg"))
            if len(images) != 81 or len({p.read_bytes() for p in images}) != 81:
                raise ValueError("Expected 81 distinct frames")
            shutil.copyfile(files / "clip.mp4", unique / "clip.mp4")
            if suite == "thumbnails":
                tasks = {key: media.TASKS["grid"] for key in ("grid", "copies", "distinct")}
                tasks["jpeg"] = ["qt"]
            else:
                tasks["distinct"] = media.TASKS["grid"]
        elif suite == "glgrid":
            tasks = {"grid": ["on"], "copies": ["on"]}
        elif focused:
            tasks = {"copies": ["on"]}

    for i in range(rounds + 1):
        for task, modes in tasks.items():
            # Keep each build's cache separate. Warm both before recording
            # samples and alternate their order on the next round.
            if (not i and task == "synthetic") or (focused and i and task == "files"):
                continue
            for mode in modes[::1 if i % 2 else -1]:
                for position, label in enumerate(list(checkouts)[::1 if i % 2 else -1], 1):
                    checkout = checkouts[label]
                    pressure = media.memory_pressure()
                    if suite == "quick":
                        values = quick.run(files, folders[label], mode, task == "synthetic",
                                           checkout / "build/gpu-test/portiko")
                    else:
                        if task in ("copies", "distinct"):
                            folder = copies if task == "copies" else unique
                            values = media.widget("grid", mode, folder, folders[label], cwd=checkout)
                        else:
                            values = media.widget(task, mode, files, folders[label], cwd=checkout)
                    print(i or "warm", task, mode, label, values, flush=True)
                    if i:
                        yield {"round": i, "order": position, "build": label, "task": task,
                               "mode": mode, "psi_full_10s": pressure, **values}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("suite", choices=["quick", "rendering", "tails", "playback", "previews", "resize",
                                          "glgrid", "thumbnails", "media"])
    parser.add_argument("baseline", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--rounds", type=int, default=5)
    parser.add_argument("--candidate", type=Path, default=quick.ROOT,
                        help="Built candidate checkout (defaults to this repository)")
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("Use at least one round")
    checkouts = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    commits = {key: media.run(["git", "rev-parse", "HEAD"], cwd=checkout)
               for key, checkout in checkouts.items()}
    data = {"commits": commits, "suite": args.suite, "kernel": platform.release(),
            "platform": os.getenv("QT_QPA_PLATFORM"), "qt": media.run(["pkg-config", "--modversion", "Qt6Quick"]),
            "mpv": media.run(["pkg-config", "--modversion", "mpv"]), "samples": []}
    with tempfile.TemporaryDirectory(prefix="portiko-pair-") as temp:
        for sample in trials(args.suite, Path(temp), checkouts, args.rounds):
            data["samples"].append(sample)
            args.output.write_text(json.dumps(data, indent=2) + "\n")


if __name__ == "__main__":
    main()

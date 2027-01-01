"""Compare Portiko's real preview and scrolling paths on a GPU-capable desktop."""
import argparse
import json
import os
import platform
import re
import subprocess
import tempfile
from pathlib import Path
from statistics import median

ROOT = Path(__file__).resolve().parents[1]
TASKS = {"video": ("off", "auto", "video"), "grid": ("off", "on"), "image": ("off", "on")}
FFMPEG = ["ffmpeg", "-nostdin", "-hide_banner", "-nostats"]


def run(args, cwd=ROOT, **kwargs):
    return subprocess.run(args, text=True, check=True, timeout=60, cwd=cwd,
                          stdout=subprocess.PIPE, **kwargs).stdout.strip()


def fixtures(folder):
    run(FFMPEG + ["-v", "error", "-f", "lavfi", "-i", "testsrc2=size=3840x2160:rate=60",
                  "-frames:v", "300", "-c:v", "libx264", "-preset", "veryfast", "-threads", "6",
                  "-crf", "21", "-an", folder / "clip.mp4"])
    image = folder / "test.jpg"
    run(FFMPEG + ["-v", "error", "-i", folder / "clip.mp4", "-frames:v", "1", "-threads", "1",
                  "-c:v", "mjpeg", "-pix_fmt", "yuvj420p", "-q:v", "2", image])
    for i in range(80):
        (folder / f"grid-{i:02}.jpg").hardlink_to(image)


def memory_pressure():
    try:
        value = re.search(r"^full avg10=([\d.]+)", Path("/proc/pressure/memory").read_text(), re.M)
        return float(value[1]) if value else None
    except OSError:
        return None


def widget(task, mode, folder, cache, cwd=ROOT):
    env = dict(os.environ, PORTIKO_GPU=mode, MESA_SHADER_CACHE_DIR=str(cache))
    data = json.loads(run(["build/render-benchmark", "--bench", task, folder], env=env, cwd=cwd))
    if task == "video" and (data["wall_ms"] < 4800 or data["paints"] < 2):
        raise RuntimeError(f"Incomplete playback: {data}")
    return data


def vaapi_jpeg(folder, device):
    # A separate pipeline experiment. Require actual VA surfaces. Never time
    # silent software fallback as JPEG acceleration. No VA postprocessing.
    args = FFMPEG + ["-benchmark", "-filter_threads", "1", "-hwaccel", "vaapi",
                     "-hwaccel_device", device, "-hwaccel_output_format", "vaapi",
                     "-threads", "1", "-loop", "1", "-i", folder / "test.jpg",
                     "-frames:v", "96", "-vf",
                     "hwdownload,format=nv12,scale=192:108:flags=bilinear,format=bgra",
                     "-f", "null", "-"]
    log = run(args, stderr=subprocess.STDOUT)
    match = re.search(r"utime=([\d.]+)s stime=([\d.]+)s rtime=([\d.]+)s", log)
    if not match or not re.search(r"frame=\s*96\s", log):
        raise RuntimeError(log)
    user, system, wall = map(float, match.groups())
    return {"cpu_ms": (user + system) * 1000, "wall_ms": wall * 1000}


def report(samples):
    for task, mode in dict.fromkeys((s["task"], s["mode"]) for s in samples):
        rows = [s for s in samples if s["task"] == task and s["mode"] == mode]
        metrics = {k: round(median(r[k] for r in rows), 2)
                   for k in rows[0] if k != "round" and isinstance(rows[0][k], (float, int))}
        actual = sorted({(r.get("renderer", ""), r.get("decoder", "")) for r in rows})
        print(task, mode, actual, metrics, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rounds", default=5, type=int)
    parser.add_argument("--output", type=Path, default=ROOT / "build/rendering.json")
    parser.add_argument("--jpeg-device", help="Also compare VA-API JPEG decoding on this render node")
    parser.add_argument("--report", type=Path, help="Read existing samples instead of launching Portiko")
    args = parser.parse_args()
    if args.report:
        report(json.loads(args.report.read_text())["samples"])
        return
    if args.rounds < 1:
        parser.error("rounds must be positive")
    subprocess.run(["make", "all", "build/render-benchmark"], cwd=ROOT, check=True)
    data = {"platform": platform.release(), "session": os.getenv("QT_QPA_PLATFORM", os.getenv("XDG_SESSION_TYPE")),
            "qt": run(["pkg-config", "--modversion", "Qt6Widgets"]),
            "mpv": run(["pkg-config", "--modversion", "mpv"]),
            "ffmpeg": run(["ffmpeg", "-version"]).splitlines()[0],
            "samples": []}
    tasks = TASKS.copy()
    if args.jpeg_device:
        tasks["jpeg"] = ("qt", "vaapi")
    with tempfile.TemporaryDirectory() as root:
        cache = Path(root) / "shaders"
        cache.mkdir()
        folder = Path(root) / "media"
        folder.mkdir()
        fixtures(folder)
        for i in range(args.rounds + 1):
            for task, modes in tasks.items():
                # Rotate who runs first. Each trial starts a fresh process.
                pos = i % len(modes)
                for mode in modes[pos:] + modes[:pos]:
                    print(f"{i or 'warmup'} {task} {mode}", flush=True)
                    pressure = memory_pressure()
                    row = (vaapi_jpeg(folder, args.jpeg_device) if mode == "vaapi" else
                           widget(task, mode, folder, cache))
                    if i:
                        data["samples"].append({"round": i, "task": task, "mode": mode,
                                                "psi_full_10s": pressure, **row})
            if i:
                args.output.write_text(json.dumps(data, indent=2) + "\n")
    report(data["samples"])


if __name__ == "__main__":
    main()

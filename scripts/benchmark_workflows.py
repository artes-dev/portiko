#!/usr/bin/env python3
"""Run in a private Xvfb session via benchmark_workflows.sh."""
import argparse
from contextlib import contextmanager, nullcontext
import json
import os
from pathlib import Path
import platform
import random
import socket
import subprocess as sp
import sys
import time


def fixtures(root):
    from PIL import Image, ImageDraw

    for name in ("large", "tree", "away", "album", "share"):
        (root / name).mkdir()
    (root / "away" / "example").touch()
    for n in range(25000):
        (root / "large" / f"report-{n:05}.txt").touch()
    for n in range(80):
        folder = root / "tree" / f"folder-{n:03}"
        folder.mkdir()
        for term in ("red", "blue", "green", "orange"):
            (folder / f"{term}-{n}.txt").touch()
        for i in range(246):
            (folder / f"document-{i:04}.txt").touch()
    for n in range(2000):
        (root / "share" / f"report-{n:04}.txt").touch()
    # No hard links or byte-identical files. A mix of spatial frequencies
    # simulates the work of decoding large JPEGs without distributing photos.
    rand = random.Random(42)
    base = Image.frombytes("RGB", (480, 320), rand.randbytes(480 * 320 * 3))
    image = base.resize((1920, 1280), Image.Resampling.BICUBIC)
    draw = ImageDraw.Draw(image)
    for n in range(1000):
        x, y = rand.randrange(1800), rand.randrange(1200)
        draw.rectangle((x, y, x + 100, y + 65), fill=rand.randrange(1 << 24))
        image.save(root / "album" / f"image-{n:04}.jpg", quality=85)


@contextmanager
def rclone(args, ready):
    process = sp.Popen(["rclone", *args, "--config", "/dev/null", "--read-only"],
                       stdout=sp.DEVNULL)
    try:
        for _ in range(200):
            if process.poll() is not None:
                raise RuntimeError("rclone stopped before the fixture was ready")
            if ready():
                break
            time.sleep(.05)
        else:
            raise RuntimeError("rclone startup timed out")
        yield
    finally:
        process.terminate()
        try:
            process.wait(timeout=8)
        except sp.TimeoutExpired:
            process.kill()
            process.wait()


@contextmanager
def loopback(root):
    """Private, read-only WebDAV server with a fresh FUSE mount per launch."""
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        address = s.getsockname()

    def up():
        with socket.socket() as s:
            return s.connect_ex(address) == 0

    mount = root / "fuse"
    mount.mkdir(exist_ok=True)
    addr = "%s:%d" % address
    with rclone(["serve", "webdav", str(root / "share"), "--addr", addr], up):
        try:
            with rclone(["mount", ":webdav:", str(mount), "--webdav-url", "http://" + addr + "/",
                         "--webdav-vendor", "other", "--vfs-cache-mode", "off",
                         "--dir-cache-time", "1m", "--poll-interval", "0"], mount.is_mount):
                yield mount
        finally:
            if mount.is_mount():
                sp.run(["fusermount3", "-u", str(mount)], check=True)


def sample(root, role, profile, phase, network):
    home = profile / phase
    home.mkdir()
    env = dict(os.environ, HOME=str(home), PORTIKO_GPU="off", PORTIKO_FIXTURES=str(root),
               QT_QPA_PLATFORM="xcb", QT_STYLE_OVERRIDE="Fusion", QT_SCALE_FACTOR="1",
               QT_QPA_PLATFORMTHEME="generic", LC_ALL="C.UTF-8")
    for name in ("CONFIG", "CACHE", "DATA", "STATE"):
        env["XDG_" + name + "_HOME"] = str(home / name.lower())
    # Share only the desktop cache across launches. The saved Grid preference
    # would otherwise change the initial view on the second launch.
    (home / "config").mkdir()
    (home / "config" / "baloofilerc").write_text("[Basic Settings]\nIndexing-Enabled=false\n")
    env["XDG_CACHE_HOME"] = str(profile / "cache")
    env.pop("PORTIKO_NETWORK", None)
    with loopback(root) if network else nullcontext() as mount:
        if mount:
            env.update(PORTIKO_NETWORK=str(mount), PORTIKO_NETWORK_COUNT="2000")
        env["PORTIKO_LAUNCH_NS"] = str(time.monotonic_ns())
        output = sp.check_output([root / role / "build/portiko", root / "large"],
                                 env=env, timeout=120)
    result = json.loads(output)
    if result["inputs"] != 180 or result["tiles"] < 4:
        raise RuntimeError("Incomplete grid workload")
    return result


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("before")
    parser.add_argument("after")
    parser.add_argument("--runs", type=int, default=5)
    parser.add_argument("--loopback", action="store_true")
    args = parser.parse_args()
    root = args.root
    fixtures(root)
    output = dict(before=args.before, after=args.after, loopback=args.loopback,
                  system=platform.release(), qt=sp.check_output(
                      ["pkg-config", "--modversion", "Qt6Widgets"], text=True).strip(), samples=[])
    for n in range(args.runs):
        for role in (("before", "after") if n % 2 == 0 else ("after", "before")):
            home = root / f"{role}-{n}-{time.monotonic_ns()}"
            home.mkdir()
            for phase in ("fresh", "return"):
                result = sample(root, role, home, phase, args.loopback)
                record = dict(run=n, role=role, phase=phase, **result)
                output["samples"].append(record)
                print(json.dumps(record), file=sys.stderr, flush=True)
    print(json.dumps(output, indent=2))


if __name__ == "__main__":
    main()

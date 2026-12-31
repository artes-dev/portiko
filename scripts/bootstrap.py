"""Verified, private toolchains for the source installer and on-device assistant."""

import hashlib
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile

# Pinned release digests from the publishers' GitHub release and HF LFS records.
BLOOD = "0.0.28"
LLAMA = "b10723"
ARTIFACTS = {
    "x86_64": (
        "x86_64",
        "6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b",
        "x64",
        "1010a6af60eb04ba4b752322ae184d2752c1571bb83a3f09341631963539c2aa",
    ),
    "aarch64": (
        "arm64",
        "657610f36a2c0b04148a651f2f1308f58ef304e11f2991a4b7e0ad2207db1bce",
        "arm64",
        "fd52e291b5c2af667d9acb7ec3cd1aabaa5eaea005496c45d9ec39758d8fd3d6",
    ),
}
MODEL = "MiniCPM5-2B-Q4_K_M.gguf"
MODEL_REV = "8ad02b786ab81e33d465e1c80562640c55ab2877"
MODEL_SHA = "ec2d5801640099e97d8d7e8003ad4d81f336e757811f03a26173dddf386602fd"


def log(message):
    print(message, file=sys.stderr, flush=True)


def artifacts():
    arch = os.uname().machine
    if arch not in ARTIFACTS:
        raise RuntimeError(f"No pinned Linux runtime for {arch}")
    return ARTIFACTS[arch]


def data_dir():
    base = os.getenv("XDG_DATA_HOME") or Path.home() / ".local/share"
    return Path(base).absolute() / "bloodfile"


def verified(path, expected):
    sha = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            sha.update(block)
    return sha.hexdigest() == expected


def fetch(url, dest, expected):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() or dest.is_symlink():
        if dest.is_file() and verified(dest, expected):
            log(f"Verified existing {dest.name}")
            return
        raise RuntimeError(f"Unexpected file at {dest}. Move it aside before retrying.")
    # Do not publish a partial or unverified download, even if the process is killed.
    with tempfile.TemporaryDirectory(dir=dest.parent) as directory:
        download = Path(directory) / dest.name
        cache = os.getenv("BLOODFILE_ARTIFACT_DIR")
        if cache and (Path(cache) / dest.name).is_file():
            log(f"Reading cached {dest.name}")
            shutil.copyfile(Path(cache) / dest.name, download)
        else:
            log(f"Downloading {dest.name}")
            subprocess.run(
                [
                    "curl",
                    "-q",
                    "--proto",
                    "=https",
                    "--proto-redir",
                    "=https",
                    "--fail",
                    "--location",
                    "--retry",
                    "3",
                    "--connect-timeout",
                    "30",
                    "--speed-limit",
                    "1024",
                    "--speed-time",
                    "90",
                    "--progress-bar",
                    "--output",
                    download,
                    url,
                ],
                check=True,
            )
        if not verified(download, expected):
            raise RuntimeError(f"SHA-256 mismatch for {dest.name}. File discarded.")
        # A second installer may have started while curl was running.
        # Linking within this directory publishes the complete file exclusively.
        os.link(download, dest)


def unpack(url, sha, target, command, extra_args=()):
    executable = target / command
    target.parent.mkdir(parents=True, exist_ok=True)
    if not executable.is_file():
        with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
            archive = Path(tmp) / url.split("/")[-1]
            fetch(url, archive, sha)
            extracted = Path(tmp) / "extracted"
            extracted.mkdir()
            subprocess.run(
                ["tar", "-xzf", archive, "-C", extracted, *extra_args], check=True
            )
            if not (extracted / command).is_file():
                raise RuntimeError(f"Missing {command} in the verified archive.")
            extracted.rename(target)
    subprocess.run([executable, "--version"], stdout=sys.stderr, check=True, timeout=20)
    return executable


def compiler():
    existing = shutil.which("blood")
    if existing:
        result = subprocess.run([existing, "--version"], capture_output=True, text=True)
        if result.returncode == 0 and result.stdout.split()[:2] == ["blood", BLOOD]:
            return Path(existing)
    arch, sha, _, _ = artifacts()
    cache = Path(os.getenv("XDG_CACHE_HOME") or Path.home() / ".cache")
    return unpack(
        f"https://github.com/anomalyco/blood/releases/download/v{BLOOD}/blood-{BLOOD}-linux-{arch}.tar.gz",
        sha,
        cache / "bloodfile" / f"blood-{BLOOD}-{arch}",
        "blood",
    )


def assistant():
    _, _, arch, sha = artifacts()
    base = data_dir()
    server = unpack(
        f"https://github.com/ggml-org/llama.cpp/releases/download/{LLAMA}/llama-{LLAMA}-bin-ubuntu-{arch}.tar.gz",
        sha,
        base / f"llama-{LLAMA}-{arch}",
        "llama-server",
        ("--strip-components=1",),
    )
    model = base / "models" / MODEL
    fetch(
        f"https://huggingface.co/openbmb/MiniCPM5-2B-GGUF/resolve/{MODEL_REV}/{MODEL}",
        model,
        MODEL_SHA,
    )
    return server, model


if __name__ == "__main__":
    def cancel(_signum, _frame):
        sys.exit("Setup cancelled.")

    signal.signal(signal.SIGTERM, cancel)
    try:
        if sys.argv[1:] == ["--compiler"]:
            print(compiler())
        elif sys.argv[1:] in ([], ["--paths"]):
            print(*assistant(), sep="\n")
        else:
            sys.exit("Usage: setup-ai [--paths]")
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        sys.exit(f"Bloodfile setup failed. {exc}")

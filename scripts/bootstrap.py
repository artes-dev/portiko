"""Verified Blood compiler for source builds."""

import hashlib
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile

# Pinned release digests from the Blood GitHub release.
BLOOD = "0.0.28"
ARTIFACTS = {
    "x86_64": (
        "x86_64",
        "6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b",
    ),
    "aarch64": (
        "arm64",
        "657610f36a2c0b04148a651f2f1308f58ef304e11f2991a4b7e0ad2207db1bce",
    ),
}


def log(message):
    print(message, file=sys.stderr, flush=True)


def artifacts():
    arch = os.uname().machine
    if arch not in ARTIFACTS:
        raise RuntimeError(f"No pinned Linux runtime for {arch}")
    return ARTIFACTS[arch]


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


def unpack(url, sha, target, command):
    executable = target / command
    target.parent.mkdir(parents=True, exist_ok=True)
    if not executable.is_file():
        with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
            archive = Path(tmp) / url.split("/")[-1]
            fetch(url, archive, sha)
            extracted = Path(tmp) / "extracted"
            extracted.mkdir()
            subprocess.run(
                ["tar", "-xzf", archive, "-C", extracted], check=True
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
    arch, sha = artifacts()
    cache = Path(os.getenv("XDG_CACHE_HOME") or Path.home() / ".cache")
    return unpack(
        f"https://github.com/anomalyco/blood/releases/download/v{BLOOD}/blood-{BLOOD}-linux-{arch}.tar.gz",
        sha,
        cache / "bloodfile" / f"blood-{BLOOD}-{arch}",
        "blood",
    )


if __name__ == "__main__":
    def cancel(_signum, _frame):
        sys.exit("Setup cancelled.")

    signal.signal(signal.SIGTERM, cancel)
    try:
        if sys.argv[1:] == ["--compiler"]:
            print(compiler())
        else:
            sys.exit("Usage: bootstrap.py --compiler")
    except (RuntimeError, OSError, subprocess.SubprocessError) as exc:
        sys.exit(f"Portiko setup failed. {exc}")

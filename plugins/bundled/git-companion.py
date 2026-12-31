#!/usr/bin/env python3
"""Read-only Git history, revision diffs and commit-pinned GitHub links for Portiko."""

import json
import os
import re
import select
import subprocess
import sys
import time
from urllib.parse import quote, urlsplit


# Never inherit a different repository, use a pager, or fetch missing objects.
ENV = {key: value for key, value in os.environ.items() if not key.startswith("GIT_")}
ENV.update(GIT_ALLOW_PROTOCOL="", GIT_NO_LAZY_FETCH="1", GIT_OPTIONAL_LOCKS="0",
           GIT_TERMINAL_PROMPT="0")
GIT = ["git", "--no-pager", "--no-replace-objects", "--literal-pathspecs",
       "-c", "core.hooksPath=/dev/null", "-c", "core.fsmonitor=false",
       "-c", "log.showSignature=false", "-c", "log.follow=false", "-c", "diff.submodule=short"]
LIMIT = 4 * 1024 * 1024
DEADLINE = time.monotonic() + 25


def git(*args, failure="Could not read the local Git repository."):
    # Raw Git errors can contain remote URLs with embedded credentials.
    with subprocess.Popen([*GIT, *args], env=ENV, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as proc:
        data = bytearray()
        try:
            while True:
                left = DEADLINE - time.monotonic()
                if left <= 0 or not select.select([proc.stdout], [], [], left)[0]:
                    sys.exit("Git took too long. Try fewer files or a smaller revision range.")
                block = os.read(proc.stdout.fileno(), 65536)
                if not block:
                    break
                data.extend(block)
                if len(data) > LIMIT:
                    sys.exit("Git output exceeds 4 MiB. Narrow the selection or revision range.")
            if proc.wait(timeout=max(0, DEADLINE - time.monotonic())):
                sys.exit(failure)
            return bytes(data)
        finally:
            if proc.poll() is None:
                proc.kill()


def resolve(revision, label):
    # Resolve once and pass only object IDs to log, ls-tree and diff.
    if (not isinstance(revision, str) or not revision or len(revision) > 256
            or revision.startswith("-") or re.search(r"[\s\x00-\x1f\x7f]", revision)):
        sys.exit(f"Invalid {label}. Enter a branch, tag, commit hash or HEAD~N.")
    error = f"Cannot resolve {label} to a local commit. Check the name and available history."
    oid = git("rev-parse", "--verify", "--end-of-options", revision + "^{commit}", failure=error).strip()
    if not re.fullmatch(rb"[0-9a-f]{40}(?:[0-9a-f]{24})?", oid):
        sys.exit(error)
    return oid.decode("ascii")


def github_url():
    # Build a fresh HTTPS link from validated components only. Never interpolate
    # the remote itself, including its username, password, query or fragment.
    error = "GitHub links require a GitHub.com HTTPS or SSH remote named origin or upstream."
    remotes = git("remote").splitlines()
    for remote in ("origin", "upstream"):
        if remote.encode() not in remotes:
            continue
        value = git("remote", "get-url", remote, failure=error).removesuffix(b"\n").decode("utf-8", "replace")
        if any(ch.isspace() for ch in value):
            continue
        scp = re.fullmatch(r"(?:[^@/:]+@)?github\.com:(.+)", value, re.IGNORECASE)
        if scp:
            path = scp[1]
        else:
            try:
                url = urlsplit(value)
                if not ((url.scheme == "https" and url.hostname == "github.com")
                        or (url.scheme == "ssh" and url.hostname in ("github.com", "ssh.github.com"))):
                    continue
                path = url.path.removeprefix("/")
            except ValueError:
                continue
        path = path.removesuffix("/").removesuffix(".git")
        if re.fullmatch(r"[a-zA-Z0-9-]+/[\w.-]+", path, re.ASCII) and path.split("/")[1] not in (".", ".."):
            return "https://github.com/" + path
    sys.exit(error)


def permalinks(paths):
    if not paths:
        sys.exit("Select one or more committed files.")
    commit = resolve("HEAD", "HEAD")
    prefix = git("rev-parse", "--show-prefix").removesuffix(b"\n").decode("utf-8")
    names = [prefix + name for name in paths]
    tracked = set()
    for record in git("ls-tree", "-z", "--full-name", commit, "--", *paths).split(b"\0"):
        if record.startswith((b"100644 blob ", b"100755 blob ")):
            tracked.add(record.split(b"\t", 1)[1])
    if not all(name.encode() in tracked for name in names):
        sys.exit("Select only regular files committed in HEAD. Untracked or newly staged files have no permalink.")
    url = github_url()
    return "\n".join(f"{url}/blob/{commit}/{quote(name)}" for name in names)


def main(request):
    if not isinstance(request, dict) or request.get("version") != 1:
        sys.exit("Unsupported Portiko protocol.")
    directory = request.get("directory")
    paths = request.get("selection")
    inputs = request.get("inputs", {})
    if not isinstance(directory, str) or not os.path.isabs(directory) or not isinstance(inputs, dict):
        sys.exit("Invalid Git Companion request.")
    if not isinstance(paths, list) or any(
        not isinstance(path, str) or "\0" in path or any(part in ("", ".", "..") for part in path.split("/"))
        for path in paths
    ):
        sys.exit("Expected relative paths inside the current folder.")
    if sum(len(path.encode()) + 1 for path in paths) > 128 * 1024:
        sys.exit("Too many paths. Select fewer files or choose their folder.")
    os.chdir(directory)
    error = "Open a Git working tree first."
    if git("rev-parse", "--is-inside-work-tree", failure=error).strip() != b"true":
        sys.exit(error)
    command = request.get("command")
    if command == "permalink":
        return permalinks(paths)
    scope = "Whole repository"
    if len(paths) == 1:
        scope = json.dumps(paths[0], ensure_ascii=False)
    elif paths:
        scope = f"{len(paths)} selected paths"
    flags = ["--no-color", "--no-ext-diff", "--no-textconv"]
    if command == "history":
        oid = resolve("HEAD", "HEAD")
        follow = ["--follow"] if len(paths) == 1 and os.path.isfile(paths[0]) else []
        log = git("log", *flags, *follow, "-100", "--no-notes", "--no-patch", "--no-decorate",
                  "--format=%h  %as  %an%n    %s%n", oid, "--", *paths)
        return f"{scope}  ·  Up to 100 recent commits\n\n" + (log.decode("utf-8", "replace") or "No commits found.")
    if command == "compare":
        start, end = inputs.get("from", "HEAD~1"), inputs.get("to", "HEAD")
        a, b = resolve(start, "from revision"), resolve(end, "to revision")
        patch = git("diff", *flags, "--no-relative", a, b, "--", *paths)
        header = f"{scope}\n{start} ({a[:12]}) → {end} ({b[:12]})\n\n"
        return header + (patch.decode("utf-8", "replace") or "No changes between these revisions.")
    sys.exit("Unknown Git Companion command.")


if __name__ == "__main__":
    try:
        result = main(json.load(sys.stdin.buffer)).encode("utf-8")
        if len(result) > LIMIT:
            sys.exit("Git output exceeds 4 MiB. Narrow the selection or revision range.")
        sys.stdout.buffer.write(result)
    except ValueError:
        sys.exit("Invalid input for Git Companion.")
    except subprocess.TimeoutExpired:
        sys.exit("Git took too long. Try a smaller selection.")
    except OSError:
        sys.exit("Cannot access the folder or run Git. Check permissions and that Git is installed.")

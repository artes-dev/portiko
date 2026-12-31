#!/usr/bin/env -S python3 -I
"""List ZIP/TAR members and copy only reviewed regular files into a new folder."""

import hashlib
import json
import os
import re
import resource
import shutil
import stat
import sys
import tarfile
import zipfile
from collections import Counter
from contextlib import contextmanager

MIB = 1024**2
MAX_ENTRIES = 10_000
MAX_SELECTED = 512 * MIB
DIR_FLAGS = os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW


def display(name):
    return "".join(c if c.isprintable() else ascii(c)[1:-1] for c in name)


def size(n):
    for unit in ("B", "KiB", "MiB", "GiB"):
        if n < 1024 or unit == "GiB":
            return f"{n:,} B" if unit == "B" else f"{n:,.1f} {unit}"
        n /= 1024


def identity(st):
    return st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns, st.st_ctime_ns


def safe_path(name):
    # TAR created from "." commonly prefixes each member with "./".
    name = re.sub(r"^(?:\./)+", "", name)
    parts = name.split("/")
    if ("\0" in name or "\\" in name or re.match(r"^[a-zA-Z]:", name) or
            len(parts) > 64 or len(name) > 1024 or
            any(p in ("", ".", "..") or len(os.fsencode(p)) > 255 for p in parts)):
        return None
    return name


@contextmanager
def directory(parent, parts, create=False):
    """Resolve components individually, never traversing a link."""
    current = os.open(".", DIR_FLAGS) if parent is None else os.dup(parent)
    try:
        for part in parts:
            if create:
                try:
                    os.mkdir(part, 0o700, dir_fd=current)
                except FileExistsError:
                    pass
            child = os.open(part, DIR_FLAGS, dir_fd=current)
            os.close(current)
            current = child
        yield current
    finally:
        os.close(current)


def catalog(archive, stamp):
    entries = {}
    counts = Counter()
    skipped = 0
    members = archive.infolist() if isinstance(archive, zipfile.ZipFile) else archive
    for index, member in enumerate(members):
        if index >= MAX_ENTRIES:
            sys.exit("Archive Inspector supports up to 10,000 entries.")
        if isinstance(member, zipfile.ZipInfo):
            if member.is_dir():
                continue
            mode = stat.S_IFMT(member.external_attr >> 16)
            regular = mode in (0, stat.S_IFREG) and not (member.flag_bits & 1)
            path, length = member.orig_filename, member.file_size
        else:
            if member.offset_data + member.size > 2048 * MIB:
                sys.exit("Expanded TAR archives must be at most 2 GiB.")
            if member.isdir():
                continue
            regular = member.type in (tarfile.REGTYPE, tarfile.AREGTYPE) and not member.issparse()
            path, length = member.name, member.size
        path = safe_path(path)
        if not regular or not path or length < 0:
            skipped += 1
            continue
        # The ID binds a row to the same archive snapshot in the follow-up process.
        key = hashlib.blake2b(repr((stamp, index, path, length)).encode(), digest_size=12).hexdigest()
        entries[key] = (path, length, member)
        counts[path] += 1
    unique = {k: rec for k, rec in entries.items() if counts[rec[0]] == 1}
    return unique, skipped + len(entries) - len(unique)


def preview(filename, entries, skipped):
    items = [{"id": key, "label": display(path), "detail": size(length)}
             for key, (path, length, _) in entries.items()]
    total = sum(row[1] for row in entries.values())
    noun = "file" if len(items) == 1 else "files"
    summary = f"{display(filename)[:300]}  ·  {len(items):,} {noun}  ·  {size(total)}"
    if skipped:
        summary += f"  ·  Skipped {skipped:,} unsafe, duplicate or unsupported entries"
    if items:
        summary += "  ·  Extract up to 512 MiB to a new folder next to the archive."
    result = json.dumps({"title": "Archive Inspector", "summary": summary, "items": items,
                         "action": "Extract selected"}, ensure_ascii=False).encode()
    if len(result) >= 4 * MIB:
        sys.exit("The archive listing exceeds Portiko’s 4 MiB preview limit.")
    sys.stdout.buffer.write(result)


def destination(parent, filename):
    stem = re.sub(r"(?i)(?:\.tar)?\.[^.]+$", "", filename).lstrip(".") or "Archive"
    stem = stem.encode()[:220].decode(errors="ignore")
    for number in range(1, 1001):
        folder = f"{stem} extracted" + (f" ({number})" if number > 1 else "")
        try:
            os.mkdir(folder, 0o700, dir_fd=parent)
            return folder
        except FileExistsError:
            pass
    sys.exit("Could not find an available folder name for extraction.")


def write_member(root, archive, path, length, member):
    parts = path.split("/")
    source = archive.open(member) if isinstance(member, zipfile.ZipInfo) else archive.extractfile(member)
    with source, directory(root, parts[:-1], True) as parent:
        flags = os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_WRONLY
        with os.fdopen(os.open(parts[-1], flags, 0o600, dir_fd=parent), "wb") as output:
            while length:
                chunk = source.read(min(length, 128 * 1024))
                if not chunk:
                    sys.exit("Incomplete file in archive.")
                output.write(chunk)
                length -= len(chunk)
            if source.read(1):
                sys.exit("Archive member exceeds its declared size.")


def extract(parent, filename, archive, entries, choices, stamp):
    if (not isinstance(choices, list) or not choices or
            any(not isinstance(k, str) or k not in entries for k in choices) or
            len(set(choices)) != len(choices)):
        sys.exit("The archive or selection has changed. Inspect the archive again.")
    # Preserve physical order to avoid repeated rewinds of compressed TAR streams.
    keys = set(choices)
    selected = [row for key, row in entries.items() if key in keys]
    if sum(row[1] for row in selected) > MAX_SELECTED:
        sys.exit("Select at most 512 MiB at a time.")
    folder = destination(parent, filename)
    root = os.open(folder, DIR_FLAGS, dir_fd=parent)
    try:
        for row in selected:
            write_member(root, archive, *row)
        if identity(os.stat(filename, dir_fd=parent, follow_symlinks=False)) != stamp:
            sys.exit("The archive changed while extracting. Inspect it again.")
    except BaseException:
        if os.path.samestat(os.fstat(root), os.stat(folder, dir_fd=parent, follow_symlinks=False)):
            os.fchdir(parent)
            shutil.rmtree(folder)
        raise
    finally:
        os.close(root)
    print(f"Extracted {len(selected)} {'file' if len(selected) == 1 else 'files'} to {display(folder)}")


def main():
    # zipfile reads the central directory before returning any members. Bound
    # memory even for archives with oversized indexes or compression headers.
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    if soft == resource.RLIM_INFINITY or soft > 384 * MIB:
        resource.setrlimit(resource.RLIMIT_AS, (384 * MIB, hard))
    req = json.load(sys.stdin)
    if (not isinstance(req, dict) or req.get("version") != 1 or
            req.get("command") not in ("inspect", "extract")):
        sys.exit("Unsupported Archive Inspector request.")
    names = req.get("selection")
    if (not isinstance(names, list) or len(names) != 1 or not isinstance(names[0], str)
            or any(p in ("", ".", "..") for p in names[0].split("/"))
            or not isinstance(req.get("directory"), str)
            or not os.path.isabs(req["directory"])):
        sys.exit("Select one archive.")
    parts = names[0].split("/")
    filename = parts.pop()
    os.chdir(req["directory"])
    with directory(None, parts) as parent:
        fd = os.open(filename, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=parent)
        with os.fdopen(fd, "rb") as source:
            st = os.fstat(fd)
            if not stat.S_ISREG(st.st_mode):
                sys.exit("Select a regular archive file.")
            stamp = identity(st)
            archive = (zipfile.ZipFile(source) if filename.lower().endswith((".zip", ".cbz", ".jar", ".apk"))
                       else tarfile.open(fileobj=source, mode="r:*"))
            with archive:
                entries, skipped = catalog(archive, stamp)
                if identity(os.fstat(fd)) != stamp:
                    sys.exit("The archive changed. Inspect it again.")
                if req["command"] == "inspect":
                    preview(filename, entries, skipped)
                else:
                    extract(parent, filename, archive, entries, req.get("choices"), stamp)


if __name__ == "__main__":
    try:
        main()
    except MemoryError:
        sys.exit("Archive exceeds the preview memory limit.")
    except (tarfile.TarError, zipfile.BadZipFile, EOFError):
        sys.exit("The archive is damaged or uses an unsupported format.")
    except (OSError, ValueError, RuntimeError) as e:
        sys.exit(f"Archive Inspector failed. {display(str(e))[:300]}")
    except Exception:
        # Individual compression modules raise their own format-specific errors.
        sys.exit("Could not decode the archive. Check its format and integrity.")

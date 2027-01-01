#!/usr/bin/env python3
"""Pair two Portiko --scan workers on the same warm Linux directories."""

import argparse
import csv
import resource
import subprocess
import tempfile
import time
from pathlib import Path
from statistics import median

# The fixture uses fixed-width names so we can time a precise record boundary
# without decoding anything on the clock.
RECORD = 25 + len(b"file-000000.txt\0")
COUNTS = (1000, 10000, 100000, 200000)
TIMINGS = ("first_256_ms", "total_ms", "cpu_ms")
MEMORY = ("pss_kib", "uss_kib", "rss_kib")


def cpu():
    usage = resource.getrusage(resource.RUSAGE_CHILDREN)
    return usage.ru_utime + usage.ru_stime


def sample_memory(process):
    # The reader has stopped halfway through a multi-MiB stream. Wait for
    # stdout to fill and verify the child hasn't exited during the reading.
    time.sleep(0.03)
    values = {}
    for line in Path(f"/proc/{process.pid}/smaps_rollup").read_text().splitlines():
        if line.endswith(" kB"):
            name, number, _ = line.split()
            values[name.rstrip(":")] = int(number)
    if process.poll() is not None:
        raise RuntimeError("Worker exited before the memory sample")
    return values["Pss"], values["Private_Clean"] + values["Private_Dirty"], values["Rss"]


def run(app, folder, count, memory):
    args = [app, "--scan", folder, "h", ""]
    boundary = (count // 2 if memory else 256) * RECORD
    initial = cpu()
    start = time.perf_counter_ns()
    with subprocess.Popen(args, stdout=subprocess.PIPE) as process:
        prefix = process.stdout.read(boundary)
        first = time.perf_counter_ns()
        if memory:
            values = sample_memory(process)
        suffix = process.stdout.read()
        status = process.wait()
        end = time.perf_counter_ns()
        used = cpu() - initial
    if status or len(prefix) != boundary or len(prefix) + len(suffix) != count * RECORD:
        raise RuntimeError(f"Failed or incomplete scan from {app}")
    if not memory:
        values = (round((first - start) / 1e6, 6), round((end - start) / 1e6, 6), round(used * 1000, 6))
    return prefix + suffix, dict(zip(MEMORY if memory else TIMINGS, values))


def measure(binaries, folder, count):
    expected, _ = run(binaries["baseline"], folder, count, False)
    names = {expected[i + 25 : i + RECORD] for i in range(0, len(expected), RECORD)}
    if names != {f"file-{i:06}.txt\0".encode() for i in range(count)}:
        raise RuntimeError("Unexpected baseline names")
    for memory, rounds in ((False, 20), (True, 5 if count >= 100000 else 0)):
        if not rounds:
            continue
        for pair in range(rounds + 1):
            for label in (binaries if pair % 2 else reversed(binaries)):
                data, metrics = run(binaries[label], folder, count, memory)
                if data != expected:
                    raise RuntimeError(f"Output differs for {count} files, {label}, pair {pair}")
                if pair:  # Discard the warm-up pair.
                    yield dict(files=count, pair=pair, build=label, **metrics)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    builds = {"baseline": args.baseline.resolve(), "candidate": args.candidate.resolve()}
    if builds["baseline"].samefile(builds["candidate"]):
        parser.error("Specify two separate binaries")
    rows = []
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        folder = Path(tmp)
        previous = 0
        for count in COUNTS:
            for i in range(previous, count):
                (folder / f"file-{i:06}.txt").touch()
            rows.extend(measure(builds, folder, count))
            previous = count
    with args.output.open("x") as stream:
        writer = csv.DictWriter(stream, ("files", "pair", "build", *TIMINGS, *MEMORY))
        writer.writeheader()
        writer.writerows(rows)
    for count in COUNTS:
        for field in TIMINGS + MEMORY:
            samples = [r for r in rows if r["files"] == count and field in r]
            if samples:
                a, b = (median(r[field] for r in samples if r["build"] == label) for label in builds)
                print(f"{count:6d} {field:12s} {a:.4f} → {b:.4f} ({1 - b/a:+.1%})")


if __name__ == "__main__":
    main()

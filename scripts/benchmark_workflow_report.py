#!/usr/bin/env python3
"""Summarize matched trials without mixing cache states or discarding slow runs."""
import argparse
import json
import math
from pathlib import Path
from statistics import median


def report(data, guard):
    pairs = {}
    tiles = set()
    for sample in data["samples"]:
        pair = (sample["run"], sample["role"], sample["phase"])
        if pair in pairs or sample["inputs"] != 180 or not 0 <= sample["late"] <= 180:
            raise ValueError(f"Duplicate or incomplete sample {pair}")
        for key, value in sample.items():
            if key.endswith("_ms") and not (math.isfinite(value) and value > 0):
                raise ValueError(f"Invalid timing {key} in {pair}")
        tiles.add(sample["tiles"])
        pairs[pair] = sample
    roles = ("before", "after")
    phases = ("fresh", "return")
    n = len(pairs) // 4
    expected = {(i, r, p) for i in range(n) for r in roles for p in phases}
    if not n or set(pairs) != expected or len(tiles) != 1 or min(tiles) < 4:
        raise ValueError("Unmatched trials or different viewport workloads")

    lines = [
        "# Standard renderer results",
        "",
        f"Each build ran {n} times with a fresh profile and {n} times with the same desktop "
        f"cache as the preceding launch. The first grid page contained {min(tiles)} images.",
        "",
        f"Median times in milliseconds compare `{data['before'][:7]}` and `{data['after'][:7]}`. "
        "Negative changes mean less time. Wins count paired trials in which the second build "
        "finished sooner.",
        "",
        "| Workload | Before | After | Change | Wins |",
        "| --- | ---: | ---: | ---: | ---: |",
    ]
    regressions = []

    def row(label, key, phase="fresh", watch=False):
        def timing(sample):
            if key == "repeat":
                return median(sample[f"search_{term}_ms"] for term in ("blue", "green", "orange"))
            return sample[key]
        before, after = [[timing(pairs[i, role, phase]) for i in range(n)] for role in roles]
        old, new = median(before), median(after)
        wins = sum(a < b for a, b in zip(after, before))
        if watch and new >= old:
            regressions.append(label)
        lines.append(f"| {label} | {old:.2f} | {new:.2f} | {100 * (new / old - 1):+.1f}% | {wins}/{n} |")

    row("Launch to populated Details paint", "startup_ms")
    row("Reopen 25,000 files", "revisit_full_ms", watch=True)
    row("First recursive search", "search_red_ms")
    row("Subsequent recursive searches", "repeat", watch=True)
    if data["loopback"]:
        row("WebDAV first rows", "network_first_ms")
        row("WebDAV complete listing", "network_full_ms")
        row("WebDAV return, first rows", "network_return_first_ms", watch=True)
        row("WebDAV return, complete listing", "network_return_full_ms")
    for phase, label in zip(phases, ("empty cache", "repeat launch")):
        row(f"First page of images, {label}", "photo_page_ms", phase, phase == "return")
        row(f"Grid scroll CPU, {label}", "scroll_cpu_ms", phase)
        row(f"Grid scroll p95 paint latency, {label}", "scroll_p95_ms", phase)

    late = [sum(v["late"] for v in pairs.values() if v["role"] == r) for r in roles]
    lines.extend(["", f"Of {n * 2 * 180:,} scheduled scroll inputs per build, "
                  f"{late[0]} before and {late[1]} after missed the 16.67 ms deadline. "
                  "The fixed input duration is excluded from speed comparisons.", ""])
    if guard and regressions:
        raise ValueError("No median improvement for " + ", ".join(regressions))
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("input", type=Path)
    parser.add_argument("--check", action="store_true", help="compare with the checked-in table")
    parser.add_argument("--guard", action="store_true", help="require faster repeat operations")
    args = parser.parse_args()
    table = report(json.loads(args.input.read_text()), args.guard)
    if args.check:
        if args.input.with_name("results.md").read_text() != table:
            raise SystemExit("Workflow table differs from the paired samples")
    else:
        print(table, end="")


if __name__ == "__main__":
    main()

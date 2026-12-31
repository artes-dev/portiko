"""Validate a complete run and render its README chart and full result tables."""

import argparse
import csv
import json
import math
from pathlib import Path
from html import escape
from statistics import median, quantiles


def task_names(env):
    small, large = env["small"], env["large"]
    return {
        "launch_small": f"Launch with {small:,} files",
        "launch_large": f"Launch with {large:,} files",
        "navigate": f"Enter folder · {large:,} files",
        "back": f"Back to {small:,} files",
        "forward": f"Forward to {large:,} files",
        "filter": f"Filter to {env['matches']:,} matches",
        "clear": "Clear the filter",
        "show_hidden": f"Show {env['hidden']:,} hidden files",
        "hide_hidden": "Hide them again",
        "reverse_sort": "Reverse name sort",
    }


def load(directory):
    env = json.loads((directory / "environment.json").read_text())
    tasks = task_names(env)
    apps = ("Portiko", "Baseline" if "baseline" in env else "Dolphin")
    samples = {}
    runs = env["runs"]
    if runs < 2:
        raise ValueError("At least two rounds are required")
    with (directory / "samples.csv").open(newline="") as stream:
        for row in csv.DictReader(stream):
            n, app, task = int(row["round"]), row["app"], row["task"]
            key = n, app, task
            if (
                not 1 <= n <= runs
                or app not in apps
                or task not in tasks
                or key in samples
            ):
                raise ValueError(f"Unexpected sample {key}")
            if int(row["order"]) != (1 if (n % 2 == 1) == (app == "Portiko") else 2):
                raise ValueError(f"Unexpected run order {key}")
            visible, ready = float(row["names_ms"]), float(row["ready_ms"])
            if not 0 < visible <= ready < math.inf:
                raise ValueError(f"Invalid timings {key}")
            samples[key] = visible, ready
    if len(samples) != 2 * runs * len(tasks):
        raise ValueError("Incomplete benchmark data")
    groups = {
        label: tuple(
            [samples[i, app, task] for i in range(1, runs + 1)] for app in apps
        )
        for task, label in tasks.items()
    }
    return env, groups


def reduction(new, old, col):
    return 100 * (1 - median(x[col] for x in new) / median(x[col] for x in old))


def tables(env, groups):
    def summary(values):
        q1, _, q3 = quantiles(values, n=4, method="inclusive")
        return f"{median(values):.1f} ({q1:.1f}–{q3:.1f})"

    comparison = "baseline" in env
    other = "Previous" if comparison else "Dolphin"
    title = (
        "Portiko before and after optimization"
        if comparison
        else "Desktop benchmark results"
    )
    version = (
        f"Portiko `{env['commit'][:7]}` compared with `{env['baseline'][:7]}`"
        if comparison
        else f"{env['portiko']} and {env['dolphin'].capitalize()}"
    )
    lines = [
        f"# {title}",
        "",
        f"{version} on {env['os']}, {env['date']}. "
        f"Each task ran {env['runs']} times per app. Lower times are better.",
        "",
        "The first number is the median time in milliseconds. The range in parentheses covers the middle 50% of runs (25th to 75th percentile). The last column counts paired rounds where Portiko took less time.",
        "",
    ]
    if comparison:
        lines += [
            "Each percentage is the reduction in median latency relative to the previous build, calculated before rounding. The builds took turns going first on the same files. The two milestones are measured within each run.",
            "",
        ]
    for col, title in enumerate(
        ["Filenames visible", "Filenames and item count visible"]
    ):
        lines += [
            f"## {title}",
            "",
            f"| Task | Portiko (ms) | {other} (ms) |"
            + (" Reduction |" if comparison else "")
            + " Portiko wins |",
            "| --- | ---: | ---: | ---: |" + (" ---: |" if comparison else ""),
        ]
        for task, (a, b) in groups.items():
            p, d = [x[col] for x in a], [x[col] for x in b]
            wins = sum(x < y for x, y in zip(p, d))
            saved = f" {reduction(a, b, col):.1f}% |" if comparison else ""
            lines.append(
                f"| {task} | {summary(p)} | {summary(d)} |{saved} {wins}/{env['runs']} |"
            )
        lines.append("")
    lines += ["[Raw samples](samples.csv) · [Test environment](environment.json)", ""]
    return "\n".join(lines)


def chart(env, groups):
    medians = {
        task: [median(x[0] for x in app) for app in apps]
        for task, apps in groups.items()
    }
    width = 1080
    height = 202 + 54 * len(groups)
    left, length = 307, 347
    step = max(1, math.ceil(max(map(max, medians.values())) / 4 / 10) * 10)
    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" viewBox="0 0 {width} {height}" font-family="DejaVu Sans, sans-serif" role="img" aria-labelledby="title desc">',
        '<title id="title">Median time to display filenames in Portiko and Dolphin</title>',
        '<desc id="desc">'
        + escape(
            " ".join(
                f"{task}, Portiko {p:.1f} ms, Dolphin {d:.1f} ms."
                for task, (p, d) in medians.items()
            )
        )
        + "</desc>",
        '<rect width="100%" height="100%" rx="18" fill="#15171f"/>',
    ]
    ink, muted = "#f4f5fb", "#b7bccd"
    colors = ["#c8a3ff", "#65c5ed"]

    def label(x, y, text, size=18, color=ink, weight=400, anchor="start"):
        lines.append(
            f'<text x="{x}" y="{y}" text-anchor="{anchor}" font-size="{size}" font-weight="{weight}" fill="{color}">{escape(str(text))}</text>'
        )

    def rule(x, y, x2, y2, stroke="#303341"):
        lines.append(f'<path d="M{x} {y}L{x2} {y2}" stroke="{stroke}"/>')

    label(30, 48, "Time to display filenames", 30, ink, 700)
    label(
        31,
        80,
        f"Median milliseconds   ·   {env['runs']} runs per app   ·   Lower is better",
        18,
        muted,
    )
    label(
        width - 30,
        48,
        env["os"] + "   /   " + env["filesystem"].capitalize(),
        17,
        muted,
        400,
        "end",
    )
    label(width - 30, 80, "Details view   ·   Warm cache", 17, muted, 400, "end")
    rule(30, 100, width - 30, 100, "#444654")
    label(31, 133, "Task", 17, muted, 700)
    for i in range(5):
        x = left + length * i / 4
        label(x, 133, i * step, 15, muted, 400, "middle")
        rule(x, 148, x, height - 54, "#515568" if not i else "#303442")
    label(778, 133, "Portiko", 17, colors[0], 700, "end")
    label(894, 133, "Dolphin", 17, colors[1], 700, "end")
    label(1047, 133, "Time saved", 17, muted, 700, "end")
    for i, (task, values) in enumerate(medians.items()):
        y = 175 + i * 54
        rule(30, y - 27, width - 30, y - 27)
        label(31, y + 6, task)
        best = values.index(min(values))
        for k, val in enumerate(values):
            bar = length * val / (step * 4)
            lines.append(
                f'<rect x="{left}" y="{y-12+14*k}" width="{bar:.3f}" height="10" rx="2" fill="{colors[k]}"/>'
            )
            label(
                [778, 894][k],
                y + 6,
                f"{val:.1f}",
                19,
                colors[k],
                700 if best == k else 400,
                "end",
            )
        saved = 100 * (1 - min(values) / max(values))
        label(
            1047,
            y + 6,
            (
                ("Portiko" if best == 0 else "Dolphin") + f"  {saved:.0f}%"
                if saved >= 0.5
                else "≈ tie"
            ),
            16,
            colors[best],
            700,
            "end",
        )
    rule(30, height - 54, width - 30, height - 54, "#444654")
    label(
        31,
        height - 22,
        "Time saved compares the faster median with the slower one for each task.",
        16,
        muted,
    )
    lines.append("</svg>")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check", action="store_true", help="Fail if the saved reports are out of date"
    )
    parser.add_argument(
        "directory", type=Path, nargs="?", default=Path("build/benchmark")
    )
    parser.add_argument(
        "--min-reduction",
        type=float,
        help="Require this percent reduction in every paired median",
    )
    args = parser.parse_args()
    env, groups = load(args.directory)
    outputs = [("results.md", tables)]
    if "baseline" not in env:
        outputs.append(("desktop.svg", chart))
    if args.min_reduction is not None:
        if "baseline" not in env:
            parser.error("--min-reduction needs a Portiko build comparison")
        for task, (new, old) in groups.items():
            for col, milestone in enumerate(("filenames", "filenames plus count")):
                gain = reduction(new, old, col)
                if gain < args.min_reduction:
                    parser.error(f"{task} ({milestone}) improved by only {gain:.2f}%")
    for name, render in outputs:
        path = args.directory / name
        content = render(env, groups)
        if args.check:
            if path.read_text() != content:
                parser.error(f"{path} does not match the recorded samples")
            print(f"Verified {path}")
        else:
            path.write_text(content)
            print(f"Generated {path}")


if __name__ == "__main__":
    main()

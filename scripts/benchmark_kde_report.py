#!/usr/bin/env python3
"""Check matched samples, then render the KDE build comparison using medians."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import median

DESKTOP = {
    "launch_small": "Launch, 100 files", "launch_large": "Launch, 10,000 files",
    "navigate": "Enter large folder", "back": "Back", "forward": "Forward",
    "filter": "Filter", "clear": "Clear filter", "show_hidden": "Show hidden",
    "hide_hidden": "Hide hidden", "reverse_sort": "Reverse name sort",
}
QUICK = {(task, mode): f"{name} · {api}"
         for task, name in [("files", "10k files"), ("synthetic", "1M synthetic")]
         for mode, api in [("vulkan", "Vulkan"), ("opengl", "OpenGL"), ("software", "Software")]}
MEDIA = {("video", "off"): "Video · Off", ("video", "auto"): "Video · Auto",
         ("video", "video"): "Video · OpenGL", ("grid", "off"): "Links · Raster",
         ("grid", "on"): "Links · OpenGL", ("copies", "off"): "Copies · Raster",
         ("copies", "on"): "Copies · OpenGL", ("image", "off"): "Resize · Raster",
         ("image", "on"): "Resize · OpenGL", ("jpeg", "qt"): "96 JPEG decodes"}
MEMORY = ["Startup", "100,000 files", "After large folder", "Image grid",
          "Back to details", "After images"]


def groups(rows, labels, key, build, rounds):
    """Require exactly one sample from each build per task, in opposite positions."""
    pairs = {task: {} for task in labels}
    for row in rows:
        task, i, j = key(row), int(row["round"]), build(row)
        if task not in pairs or not 1 <= i <= rounds or j not in (0, 1) or (i, j) in pairs[task]:
            raise ValueError(f"Unexpected sample {task}, round {i}, build {j}")
        pairs[task][i, j] = row
    result = {}
    for task, group in pairs.items():
        if len(group) != rounds * 2:
            raise ValueError(f"Incomplete pairs for {task}")
        previous = None
        for i in range(1, rounds + 1):
            order = [int(group[i, j]["order"]) for j in (0, 1)]
            if sorted(order) != [1, 2] or order == previous:
                raise ValueError(f"Unbalanced pair for {task}, round {i}")
            previous = order
        result[task] = [[group[i, j] for i in range(1, rounds + 1)] for j in (0, 1)]
    return result


def medians(pair, name):
    def read(row):
        value = float(row[name])
        if not math.isfinite(value) or value < 0:
            raise ValueError(f"Invalid {name} sample")
        return value / 1024 if name.endswith("_kib") else value

    return [median(map(read, side)) for side in pair]


def percentage(gain, signed=False):
    # Don't print e.g. 29.961% as 30.0% when the threshold was missed.
    if 29.95 <= gain < 30:
        if gain >= 29.995:
            return "<30%"
        return f"{gain:.2f}%" if not signed else f"{gain:+.2f}%"
    if signed:
        return f"{gain:+.1f}%" if abs(gain) >= 0.05 else "0.0%"
    return f"{gain:.1f}%"


def comparison(pair, name):
    old, new = medians(pair, name)
    precision = 3 if name.startswith("submit") or name == "gui_paint_p95_ms" else 2
    numbers = f"{old:.{precision}f} → {new:.{precision}f}"
    if not old:
        return numbers
    reduction = 100 * (old - new) / old
    percent = percentage(reduction, signed=True)
    if reduction >= 30:
        percent = "**" + percent + "**"
    return f"{numbers} ({percent})"


def measurements(title, labels, data, metrics):
    lines = ["## " + title, "", "| Workload | " + " | ".join(metrics.values()) + " |",
             "| --- |" + " ---: |" * len(metrics)]
    for task, label in labels.items():
        values = [comparison(data[task], key) for key in metrics]
        lines.append("| " + label + " | " + " | ".join(values) + " |")
    return "\n".join(lines)


def counts(pair, metric):
    return " → ".join(", ".join(str(r[metric]) for r in side) for side in pair)


def paced(task, metric):
    # The virtual display controls the frame interval. The video and
    # interaction streams also have fixed durations. JPEG decoding has no
    # pacing. All CPU, submission, ready and paint times remain scored.
    return (metric in ("intervalMs", "intervalP95Ms") or
            (metric == "wall_ms" and task[0] in ("video", "grid", "copies", "image")))


COUNTERS = {"idleFrames1s", "frame-drop-count", "decoder-frame-drop-count"}


def check_samples(label, metric, old, samples):
    """Check individual trials so a median can't hide an isolated failure."""
    if not old and metric in COUNTERS:
        count = sum(value != 0 for value in samples)
        if count:
            return f"{label} {metric} was nonzero in {count} candidate run(s) with a zero baseline"
    # At 60 Hz a two-refresh frame takes 33.3 ms. Flag intervals closer to
    # two refreshes than one, and runs where the display clock was missing.
    if metric in ("intervalMs", "intervalP95Ms"):
        if any(not 0.5 < value * 60 / 1000 < 1.5 for value in samples):
            return f"{label} {metric} fell outside the single-refresh range on the 60 Hz display"


def target_summary(series, require_goal):
    lines = ["## Progress toward the 30% goal", "",
             "Each measurement pairs one workload with one metric. Checks cover the five-second clip, "
             "the 120 paced inputs, display frame intervals and counters that start at zero. "
             "The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, "
             "paint latency, memory and every other variable metric. All values appear above.", "",
             "| Table | ≥30% lower | <30% lower | Same or higher | Checks |",
             "| --- | ---: | ---: | ---: | ---: |"]
    passed = total = checks = 0
    failures, warnings = [], []
    for title, values in series:
        scored = []
        for task, label, metric, (old, new), samples in values:
            if not old and metric not in COUNTERS:
                raise ValueError(f"Invalid zero baseline for {label} {metric}")
            if not old or paced(task, metric):
                warning = check_samples(label, metric, old, samples)
                if warning:
                    warnings.append(warning)
                continue
            gain = 100 * (old - new) / old
            scored.append(gain)
            if gain < 30:
                failures.append(f"{label} {metric} reduction {gain:+.3f}%")
        target = sum(gain >= 30 for gain in scored)
        lower = sum(0 < gain < 30 for gain in scored)
        missed = len(scored) - target - lower
        count = len(values) - len(scored)
        lines.append(f"| {title} | {target} | {lower} | {missed} | {count} |")
        total += len(scored)
        passed += target
        checks += count
    lines.extend(["", f"**{passed} of {total}** variable measurements reached the goal. "
                  f"The {checks} checks are separate. Percentages use unrounded medians."])
    if warnings:
        lines.extend(["", "### Correctness warnings", ""] + ["- " + issue for issue in warnings])
    if require_goal and (failures or warnings):
        raise SystemExit(f"{passed} of {total} variable measurements reached 30%.\n" +
                         "\n".join(warnings + failures))
    return "\n".join(lines)


def desktop_results(desktop):
    lines = ["## Desktop latency in ms", "",
             "The last two columns count matched rounds using the time to display both names and count. "
             "The percentage beside each time compares the two medians across all rounds.", "",
             "| Workload | Names visible | Names and count | Quicker | At least 30% less time |",
             "| --- | ---: | ---: | ---: | ---: |"]
    for task, label in DESKTOP.items():
        pair = desktop[task]
        rounds = len(pair[0])
        names = comparison(pair, "names_ms")
        ready = comparison(pair, "ready_ms")
        times = [(float(a["ready_ms"]), float(b["ready_ms"])) for a, b in zip(*pair)]
        quicker = sum(b < a for a, b in times)
        target = sum(a > 0 and 10 * b <= 7 * a for a, b in times)
        lines.append(f"| {label} | {names} | {ready} | {quicker}/{rounds} | {target}/{rounds} |")
    return "\n".join(lines)


def chart(samples, labels, title, description, heading, subtitle):
    """Plot latency reductions around zero, including any regressions."""
    values = [medians(samples[task], "ready_ms") for task in labels]
    height = 132 + 39 * len(labels)
    gains = [100 * (old - new) / old for old, new in values]
    left = min(0, 10 * math.floor(min(gains) / 10))
    right = max(40, 10 * math.ceil(max(gains) / 10))

    def x(value):
        return round(278 + 380 * (value - left) / (right - left), 2)

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 960 {height}" width="960" height="{height}" '
        'role="img" aria-labelledby="title desc" font-family="DejaVu Sans, sans-serif">',
        f'<title id="title">{title}</title>',
        f'<desc id="desc">{description} '
        'The dashed line marks the 30 percent goal. The full table follows.</desc>',
        f'<rect width="960" height="{height}" rx="14" fill="#15191f"/>',
        '<g fill="#f1f4f7"><text x="24" y="40" font-size="23" font-weight="bold">'
        f'{heading}</text>',
        f'<text x="24" y="70" font-size="15" fill="#c0c9d6">{subtitle}</text>',
        '<text x="748" y="70" font-size="15" text-anchor="end" fill="#c0c9d6">Reduction</text>',
        '<text x="936" y="70" font-size="15" text-anchor="end" fill="#c0c9d6">Before → after (ms)</text>',
    ]
    for i, (name, (old, new), gain) in enumerate(zip(labels.values(), values, gains)):
        y = 111 + 39 * i
        ink = "#68d5be" if gain >= 30 else "#a3b7d0" if gain >= 0 else "#ff9788"
        start = min(x(0), x(gain))
        width = abs(x(0) - x(gain))
        label = percentage(gain).replace("<", "&lt;")
        parts.extend([
            f'<text x="24" y="{y}" font-size="16">{name}</text>',
            f'<rect x="278" y="{y-13}" width="380" height="13" rx="3" fill="#2a303a"/>',
            f'<rect x="{start}" y="{y-13}" width="{width:.2f}" height="13" rx="3" fill="{ink}"/>',
            f'<text x="748" y="{y}" text-anchor="end" font-size="16" fill="{ink}">{label}</text>',
            f'<text x="936" y="{y}" text-anchor="end" font-size="16">{old:.2f} → {new:.2f}</text>',
        ])
    parts.extend([
        f'<path d="M{x(30)} 86V{height-48}" stroke="#ffda88" stroke-width="2" stroke-dasharray="4 4"/>',
        f'<text x="{x(30)}" y="{height-24}" text-anchor="middle" fill="#ffda88" font-size="15">30% goal</text>',
        '</g></svg>',
    ])
    return "\n".join(parts) + "\n"


def video_followup(folder):
    """Build the playback tables separately from the full KDE score."""
    main = json.loads((folder / "previews.json").read_text())
    control = json.loads((folder / "paints.json").read_text())
    if main["suite"] != "previews" or main["platform"] != "wayland":
        raise ValueError("Expected a paired Wayland playback study")
    if (main["commits"]["candidate"] != control["commits"]["candidate"] or
            len(set(main["commits"].values()) | set(control["commits"].values())) != 3):
        raise ValueError("Expected two references and one common playback candidate")
    modes = {"off": "Off", "auto": "Automatic", "video": "OpenGL"}
    views = {("off", False): "Off", ("auto", False): "Automatic", ("auto", True): "Automatic fullscreen"}

    def build(row):
        if row.get("task", "video") != "video":
            raise ValueError("Unexpected non-video sample")
        if row["renderer"] != ("OpenGL" if row["mode"] == "video" else "raster"):
            raise ValueError("Unexpected video renderer")
        if row["wall_ms"] < 4800 or row["paints"] < 2:
            raise ValueError("Incomplete playback")
        return ["baseline", "candidate"].index(row["build"])

    standard = groups(main["samples"], modes, lambda row: row["mode"], build, 6)
    extra = groups(control["samples"], views, lambda row: (row["mode"], row["fullscreen"]), build, 3)
    for key, pair in extra.items():
        for old, new in zip(*pair):
            if any(old[field] != new[field] for field in ("width", "height", "rgb", "decoder")):
                raise ValueError(f"Playback inputs or initial images differed for {key}")
            if (old["width"], old["height"]) != ((1680, 944) if key[1] else (305, 171)):
                raise ValueError(f"Unexpected playback dimensions for {key}")
    drops = ["## Playback by round", "",
             "| Mode | Renderer drops | Decoder drops | Paint events |",
             "| --- | --- | --- | --- |"]
    for mode, name in modes.items():
        data = standard[mode]
        drops.append(f"| {name} | {counts(data, 'frame-drop-count')} | "
                     f"{counts(data, 'decoder-frame-drop-count')} | {counts(data, 'paints')} |")
    return [
        measurements("Standard playback in ms", modes, standard, {
            "details_ms": "Initial listing", "ready_ms": "Preview ready", "cpu_ms": "CPU", "wall_ms": "Elapsed"}),
        measurements("Proportional memory in MiB", modes, standard, {
            "details_kib": "Initial listing", "active_kib": "Playback", "after_kib": "After closing"}),
        "\n".join(drops),
        measurements("Raster control in ms", views, extra, {
            "gui_paint_p95_ms": "GUI paint p95", "cpu_ms": "CPU", "wall_ms": "Elapsed"}),
    ]


def scanner_tables(rows):
    """The optional worker diagnostic has separate timed and blocked-reader trials."""
    counts = (1000, 10000, 100000, 200000)
    timings = {"first_256_ms": "First 256 records", "total_ms": "Complete scan", "cpu_ms": "Total CPU"}
    memory = {"pss_kib": "PSS", "uss_kib": "USS", "rss_kib": "RSS"}
    sections = [
        "## Directory worker\n\nThe [worker samples](scan.csv) time the Blood process from launch. "
        "The first timing ends when the caller has read 256 records. The desktop still has to "
        "decode, sort and paint them. These diagnostics are separate from the application score.",
    ]
    measured = {False: [], True: []}
    for index, row in enumerate(rows):
        blocked = bool(row["pss_kib"])
        fields = {key for key in (*timings, *memory) if row[key]}
        if fields != (memory if blocked else timings).keys() or any(float(row[k]) <= 0 for k in fields):
            raise ValueError("Invalid scanner measurement")
        # Each pair occupies consecutive CSV rows in execution order.
        measured[blocked].append(dict(row, round=row["pair"], order=index % 2 + 1))
    for title, blocked, rounds, sizes in [
        ("Worker time in ms, 20 pairs", False, 20, counts),
        ("Worker memory halfway through the output in MiB, five pairs", True, 5, counts[2:]),
    ]:
        labels = {n: f"{n:,} files" for n in sizes}
        data = groups(measured[blocked], labels, lambda r: int(r["files"]),
                      lambda r: ["baseline", "candidate"].index(r["build"]), rounds)
        sections.append(measurements(title, labels, data, memory if blocked else timings))
    return sections


def report(folder, require_goal=False):
    def csv_rows(name):
        with (folder / name).open() as source:
            return list(csv.DictReader(source))

    def load(name):
        return json.loads((folder / name).read_text())

    env = load("environment.json")
    unified = (folder / "media.json").exists()
    if unified:
        # A complete run always compares the same two builds. Never overlay
        # one of the earlier studies' per-workload follow-ups on this data.
        extras = ("navigation.json", "rows.json", "rendering.json", "glgrid.json", "previews.json",
                  "thumbnails.json", "tails.json", "playback.json")
        if any((folder / name).exists() for name in extras):
            raise ValueError("Cannot mix full comparison and follow-up samples")
        if env["runs"] != 20 or env["commit"] == env["baseline"]:
            raise ValueError("Expected 20 desktop pairs with distinct builds")
        if (env["small"], env["large"], env["hidden"], env["matches"]) != (100, 10000, 200, 100):
            raise ValueError("Mismatched desktop workload")

    def desktop_pairs(name):
        return groups(csv_rows(name), DESKTOP, lambda r: r["task"],
                      lambda r: ["Baseline", "Portiko"].index(r["app"]), env["runs"])

    desktop = desktop_pairs("samples.csv")
    navigation_files = ("navigation.json", "navigation.csv", "navigation-memory.csv")
    navigation = any((folder / f).exists() for f in navigation_files)
    if navigation:
        if not all((folder / f).is_file() for f in navigation_files):
            raise ValueError("Incomplete navigation rerun")
        updated = load("navigation.json")
        for field in ("baseline", "runs", "small", "large", "hidden", "matches"):
            if updated[field] != env[field]:
                raise ValueError(f"Different navigation {field}")
        desktop = desktop_pairs("navigation.csv")

    def memory_pairs(name):
        return groups(csv_rows(name), MEMORY, lambda r: r["task"], lambda r: int(r["binary"]) - 1, 5)

    memory = memory_pairs("memory.csv")

    def suite(name, labels, rounds, filename=None):
        raw = load(filename or name + ".json")
        if raw.get("suite") != name or raw["commits"]["baseline"] != env["baseline"]:
            raise ValueError(f"Wrong reference or suite for {name}")
        if unified and (raw["commits"]["candidate"] != env["commit"] or raw["kernel"] != env["kernel"]
                        or raw["qt"] != env["qt"] or raw["platform"] != "wayland"):
            raise ValueError(f"Mismatched build or environment for {name}")
        for row in raw["samples"]:
            task, mode = row["task"], row["mode"]
            if task in ("files", "synthetic"):
                size = 10000 if task == "files" else 1000000
                if (row["backend"].lower() != mode or row["count"] != size or
                        row["frames"] != 120 or row["scrollPx"] < 4300 or
                        not 1 <= row["delegates"] <= 200 or row["synthetic"] != (task == "synthetic")):
                    raise ValueError("Mismatched Qt Quick workload")
            elif task != "jpeg":
                renderer = "OpenGL" if mode in ("on", "video") else "raster"
                if row["renderer"] != renderer:
                    raise ValueError(f"{mode} used {row['renderer']} for {task}")
                if task == "video" and (row["wall_ms"] < 4800 or row["paints"] < 2):
                    raise ValueError("Incomplete video")
                if task != "video" and (row["paints"] < 120 or row["wall_ms"] < 119 * 20):
                    raise ValueError("Incomplete input stream")
        return groups(raw["samples"], labels, lambda r: (r["task"], r["mode"]),
                      lambda r: ["baseline", "candidate"].index(r["build"]), rounds)

    quick = suite("quick", QUICK, 5)
    original_quick = None
    if (folder / "rows.json").exists():
        # The delegate is shared by all three renderers. Replace the whole
        # suite, including both sides of each pair and the hardware results.
        original_quick = quick
        quick = suite("quick", QUICK, 5, "rows.json")
    distinct = {("distinct", "off"): "Distinct · Raster", ("distinct", "on"): "Distinct · OpenGL"}
    if unified:
        grids = suite("media", {**MEDIA, **distinct}, 5)
        media = {case: grids[case] for case in MEDIA}
    else:
        media = suite("rendering", MEDIA, 3)
    glgrid = {k: v for k, v in MEDIA.items() if k[0] in ("grid", "copies") and k[1] == "on"}
    earlier = {}
    if (folder / "glgrid.json").exists():
        # This revision changed only the OpenGL grid allocator policy. Redo
        # every measurement for those workloads, including both references.
        earlier = {case: media[case] for case in glgrid}
        media.update(suite("glgrid", glgrid, 6))
    paints = {k: v for k, v in MEDIA.items() if k[0] in ("image", "grid", "copies")}
    video = {k: v for k, v in MEDIA.items() if k[0] == "video"}
    original_video = {}
    if (folder / "previews.json").exists():
        original_video = {case: media[case] for case in video}
        # Switch the complete set of video measurements together. Both
        # sides of each comparison must come from the same session.
        media.update(suite("previews", video, 6))
    thumbnails = (folder / "thumbnails.json").exists()
    if thumbnails != (folder / "thumbnail-memory.csv").exists():
        raise ValueError("Need both thumbnail and desktop memory reruns")
    charts = {"desktop.svg": chart(
        desktop, DESKTOP, "Portiko desktop latency reduction",
        "Median time until filenames and item counts match the reference image.",
        "Time to display filenames and item counts", "Median latency reduction by desktop task")}
    if thumbnails:
        # Refresh all memory, grid and JPEG cells together. Keep the new
        # distinct-image control separate from the original comparison.
        memory = memory_pairs("thumbnail-memory.csv")
        repeated = {k: v for k, v in MEDIA.items() if k[0] in ("grid", "copies", "jpeg")}
        grids = suite("thumbnails", {**repeated, **distinct}, 5)
        media.update({case: grids[case] for case in repeated})
    if thumbnails or unified:
        rows = {(task, mode): f"{label} · {api}"
                for mode, api in (("off", "Raster"), ("on", "OpenGL"))
                for task, label in (("grid", "Hard links"), ("copies", "Copies"), ("distinct", "Distinct"))}
        charts["grid.svg"] = chart(
            grids, rows, "Portiko thumbnail grid latency reduction",
            "Time from switching to grid view until the visible thumbnail jobs finish.",
            "Time to load visible thumbnails", "Median reduction over five pairs per workload")
    if navigation:
        memory = memory_pairs("navigation-memory.csv")
    widgets = {**video, **paints}
    def entries(labels, data, metrics):
        return [(k, labels[k], name, medians(data[k], name), [float(row[name]) for row in data[k][1]])
                for k in labels for name in metrics]

    series = [("Desktop latency in ms", entries(DESKTOP, desktop, ("names_ms", "ready_ms")))]

    def table(title, labels, data, metrics):
        series.append((title, entries(labels, data, metrics)))
        return measurements(title, labels, data, metrics)

    sections = [
        "# Portiko before and after",
        "Timing and resource cells show the baseline median → candidate median and the percentage reduction. "
        "Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. "
        "A zero baseline has no percentage. [Method, revisions and raw data](README.md).",
        "![Reduction in median desktop latency with the 30% goal marked](desktop.svg)",
        desktop_results(desktop),
        table("Desktop memory in MiB", dict(zip(MEMORY, MEMORY)), memory,
              {"pss_kib": "PSS", "uss_kib": "USS", "rss_kib": "RSS"}),
        table("Qt Quick startup in ms", QUICK, quick,
              {"firstRowsMs": "First rows", "allRowsMs": "All rows"}),
        table("Qt Quick frame submission in ms", QUICK, quick,
              {"submitMs": "Median", "submitP95Ms": "95th percentile"}),
        table("Qt Quick memory and idle work", QUICK, quick,
              {"PssMiB": "PSS in MiB", "RssMiB": "RSS in MiB", "idleFrames1s": "Idle frames in 1 s"}),
        table("Preview and grid latency in ms", widgets, media,
              {"details_ms": "Initial listing", "ready_ms": "Preview or grid ready"}),
        table("Rendering CPU time and wall time in ms", MEDIA, media,
              {"cpu_ms": "Process CPU", "wall_ms": "Elapsed"}),
        table("Grid and resize input to paint in ms", paints, media,
              {"paint_p95_ms": "95th percentile"}),
        table("Preview and grid PSS in MiB", widgets, media,
              {"details_kib": "Initial listing", "active_kib": "Active", "after_kib": "After closing"}),
        table("Video frame drops", video, media,
              {"frame-drop-count": "Renderer", "decoder-frame-drop-count": "Decoder"}),
        table("Qt Quick frame intervals in ms", QUICK, quick,
              {"intervalMs": "Median", "intervalP95Ms": "95th percentile"}),
        target_summary(series, require_goal),
    ]
    if (folder / "tails.json").exists():
        metrics = {("copies", "on"): ("OpenGL grid paint", "paint_p95_ms", media),
                   ("synthetic", "vulkan"): ("Vulkan frame interval", "intervalP95Ms", quick)}
        repeat = suite("tails", metrics, 6)
        lines = ["## Follow-up on variable frame times", "",
                 "The initial results above include two large p95 slowdowns. We repeated each test "
                 "six times per build, with each build going first three times. These samples stay separate "
                 "from the original study. Wins count pairs where the candidate took less time.", "",
                 "| 95th percentile in ms | Original | Repeat | Repeat wins |", "| --- | ---: | ---: | ---: |"]
        for case, (label, metric, original) in metrics.items():
            first = comparison(original[case], metric)
            second = comparison(repeat[case], metric)
            wins = sum(b[metric] < a[metric] for a, b in zip(*repeat[case]))
            lines.append(f"| {label} | {first} | {second} | {wins}/6 |")
        sections.append("\n".join(lines))
    if (folder / "playback.json").exists():
        case = ("video", "video")
        repeat = suite("playback", [case], 6)[case]
        lines = ["## OpenGL video follow-up", "",
                 "We repeated the five-second clip after seeing intermittent frame drops. " +
                 ("Only the new decoder trials count toward the current score. " if original_video else
                  "These six additional pairs are separate from the three scored pairs. ") +
                 "Each cell shows reference → candidate.", "",
                 "| Pairs | Preview ready (ms) | CPU (ms) | Renderer drops by round | Decoder drops by round |",
                 "| --- | ---: | ---: | --- | --- |"]
        records = [("Scored", media[case]), ("Repeat", repeat)]
        if original_video:
            records = [("Original", original_video[case]), ("Repeat", repeat),
                       ("New decoder settings", media[case])]
        for label, pair in records:
            lines.append(f"| {label} | {comparison(pair, 'ready_ms')} | {comparison(pair, 'cpu_ms')} | "
                         f"{counts(pair, 'frame-drop-count')} | {counts(pair, 'decoder-frame-drop-count')} |")
        sections.append("\n".join(lines))
    if original_video:
        first = load("rendering.json")["commits"]["candidate"][:7]
        last = load("previews.json")["commits"]["candidate"][:7]
        unchanged = "All non-video measurements retain their original samples."
        if original_quick:
            unchanged = "Desktop, grid, image and JPEG measurements retain their original samples."
        if thumbnails:
            unchanged = "Desktop latency and image resizing retain their original samples."
        if navigation:
            unchanged = "Image resizing retains its original samples."
        sections.insert(2, f"Video results use six new pairs per mode at `{last}` after changing decoder "
                        f"settings. The original three pairs per mode at `{first}` appear below. {unchanged}")
        sections.append(measurements("Earlier video timings in ms", video, original_video, {
            "details_ms": "Listing", "ready_ms": "Ready", "cpu_ms": "CPU", "wall_ms": "Elapsed"}))
        sections.append(measurements("Earlier video PSS in MiB", video, original_video, {
            "details_kib": "Initial listing", "active_kib": "Active", "after_kib": "After closing"}))
        sections.append(measurements("Earlier video frame drops", video, original_video, {
            "frame-drop-count": "Renderer", "decoder-frame-drop-count": "Decoder"}))
    if earlier:
        first = load("rendering.json")["commits"]["candidate"][:7]
        last = load("glgrid.json")["commits"]["candidate"][:7]
        sections.insert(2, f"Both OpenGL grid workloads use six fresh pairs at `{last}` after a change to "
                        f"thumbnail memory management. All other results are from `{first}`. "
                        "The earlier OpenGL grid measurements appear at the end for comparison.")
        sections.append(measurements("Earlier OpenGL grid trials", glgrid, earlier, {
            "details_ms": "Listing (ms)", "ready_ms": "Ready (ms)", "cpu_ms": "CPU (ms)",
            "wall_ms": "Elapsed (ms)", "paint_p95_ms": "Paint p95 (ms)"}))
        sections.append(measurements("Earlier OpenGL grid PSS in MiB", glgrid, earlier, {
            "details_kib": "Initial listing", "active_kib": "Active", "after_kib": "After closing"}))
    if original_quick:
        first = load("quick.json")["commits"]["candidate"][:7]
        last = load("rows.json")["commits"]["candidate"][:7]
        sections.insert(2, f"Qt Quick results use [five new pairs for each of the six workloads](rows.json) "
                        f"at `{last}`. The [previous measurements](quick.json) at `{first}` are separate "
                        "from the current score.")
        sections.append(measurements("Earlier Qt Quick frame submission in ms", QUICK, original_quick, {
            "submitMs": "Median", "submitP95Ms": "95th percentile"}))
    if thumbnails:
        last = load("thumbnails.json")["commits"]["candidate"][:7]
        previous = "Earlier desktop memory" if navigation else "Desktop memory"
        sections.insert(2, f"[{previous}](thumbnail-memory.csv), [grid and JPEG results](thumbnails.json) "
                        f"use five new pairs per workload at `{last}`. The [original memory](memory.csv) "
                        "and [original rendering](rendering.json) samples are available for comparison.")
    if unified:
        sections.insert(2, f"All workloads compare `{env['baseline'][:7]}` with `{env['commit'][:7]}`. "
                        "The [desktop timings](samples.csv) use 20 pairs per task. "
                        "[Memory](memory.csv), [Qt Quick](quick.json) and [media](media.json) "
                        "use five pairs per workload.")
        lines = ["## Video playback by round", "",
                 "Each cell lists all five rounds for the reference → candidate. "
                 "A median of zero can hide intermittent dropped frames.", "",
                 "| Mode | Renderer drops | Decoder drops | Paint events |",
                 "| --- | --- | --- | --- |"]
        for case, label in video.items():
            pair = media[case]
            lines.append(f"| {label} | {counts(pair, 'frame-drop-count')} | "
                         f"{counts(pair, 'decoder-frame-drop-count')} | {counts(pair, 'paints')} |")
        sections.append("\n".join(lines))
    if thumbnails or unified:
        sections.append("## Distinct-image control\n\n"
                        "This additional workload uses 81 different 4K frames. The two original grids "
                        "use the same image for every thumbnail. This control shows how performance "
                        "changes when the grid cannot reuse decoded images. It is separate from the "
                        "original score.")
        sections.append(measurements("Distinct images in ms", distinct, grids, {
            "details_ms": "Listing", "ready_ms": "Ready", "cpu_ms": "CPU",
            "wall_ms": "Elapsed", "paint_p95_ms": "Paint p95"}))
        sections.append(measurements("Distinct image PSS in MiB", distinct, grids, {
            "details_kib": "Initial listing", "active_kib": "Active", "after_kib": "After closing"}))
    if navigation:
        sections.insert(2, f"The [desktop timings](navigation.csv) and [memory](navigation-memory.csv) "
                        f"use {updated['runs']} and five pairs respectively at "
                        f"[`{updated['commit'][:7]}`](navigation.json). "
                        "The [earlier desktop timings](samples.csv) are separate from the score.")
    if (folder / "scan.csv").exists():
        sections.extend(scanner_tables(csv_rows("scan.csv")))
    return {"results.md": "\n\n".join(sections) + "\n", **charts}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--require-goal", action="store_true",
                        help="Fail on any missed 30%% target or correctness warning")
    args = parser.parse_args()
    for filename, content in report(args.folder, args.require_goal).items():
        output = args.folder / filename
        if args.check:
            if output.read_text() != content:
                raise SystemExit(f"Stale report in {output}")
        else:
            output.write_text(content)

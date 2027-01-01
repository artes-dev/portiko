# KDE build performance

The [latest complete study](stream/README.md) compares the desktop, Qt Quick and media workloads with the original KDE build. It also measures scanner latency, CPU time and memory in folders with up to 200,000 files.

This page records the first study. The [photo resize comparison](resize/README.md) measures CPU time and input latency while dragging the Inspector divider. The [playback follow-up](video/README.md) measures 4K video in the Inspector and fullscreen. The [desktop follow-up](focus/README.md) covers filtering, history and memory, including a separate test that times Ctrl+F with the first keystroke. The [filename study](names/README.md) measures the cost of sharing repeated filename segments in large directories. Earlier rounds covered [GPU scrolling and the directory model](scroll/README.md), [panels, listing memory and media](panels/README.md), [icons and thumbnails](paint/README.md), [compact filenames](compact/README.md) and [filtering and layout](followup/README.md).

[All measurements](results.md) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](rendering.json) · [Follow-up](tails.json) · [Environment](environment.json)

The desktop window displayed file names and counts sooner in all ten tasks. Five reduced latency by at least 30%. Entering the large folder took **18.71 ms** instead of **35.43 ms**. Small-folder startup fell from 145.29 to 138.88 ms, a 4.4% reduction. The full suite did not meet the 30% goal.

For 10,000 real files, the Qt Quick window reached a full listing 9.7% sooner on Vulkan, 35.0% sooner on OpenGL and 47.3% sooner in software. Vulkan launch times for the candidate ranged from 368 to 1,145 ms. With a million synthetic rows, Vulkan fell from 3,099 to 717 ms. Both GPU backends stopped submitting idle frames during the one-second observation after the real folder opened.

The standard desktop used 27.07 MiB of proportional memory with 100,000 files open, down from 28.94 MiB. The empty window stayed near 19 MiB. The raster grid opened 79.4% sooner for hard links and 45.8% sooner for independent copies. Resizing a raster image consumed 41.6% less CPU, with 11.7% higher active PSS. The automatic video preview appeared 33.8% sooner, but playback consumed 10.8% more CPU and dropped 13 frames at the median, up from 12.

Two 95th-percentile measurements worsened in the first study. Repainting the OpenGL copies grid took 46.79 ms, up from 33.10 ms. The Vulkan frame interval with a million rows rose from 18.51 to 31.38 ms. In a [separate six-pair follow-up](results.md#follow-up-on-variable-frame-times), the OpenGL paint time increased 4.4% and the Vulkan interval decreased 1.8%. Each build won three pairs in both tests. The size of the original slowdowns was not reproducible, and the data do not establish smoother scrolling.

## What changed

- Portiko stores common directory records in 16 bytes, with a separate table for wide values. Short ASCII names use a stable radix sort. Unicode, natural ordering and metadata sorts keep the comparator path.
- The desktop view reuses prepared text and the unfiltered row order. The Blood scanner starts while the desktop prepares the window or changes locations. A fast local read publishes one sorted model. Slower reads can still show an early batch.
- The Qt Quick window creates hidden controls on demand, keeps fewer offscreen rows and avoids an initial scrollbar animation.
- The grid reuses the most recent hard-linked thumbnail after checking the opened file and metadata. It can decode up to four small JPEGs at a time. The inspector reuses a reduced image during resizing and combines redundant playback notifications.

## How to read the numbers

The reference is Portiko `91651ee` with the KDE interface. The desktop, memory and rendering runs used `7f6d6d5`. The Qt Quick runs used `7a0b736`, before a further desktop scheduling pass, a filter change and a decoded-filename visibility fix. The follow-up used `26e4094`, which also includes tests for the deferred controls. These are local before and after measurements. The [Dolphin comparison](../results.md) used an older release and a different interface.

The reduction is `(baseline median − candidate median) / baseline median × 100`, calculated before rounding. Each side uses every scored run. The 95th-percentile columns show the median of the per-run percentiles. In the desktop and GPU suites, each pair of builds takes turns going first. An interval near 16.67 ms is normal at 60 Hz. The five-second clip and paced input streams have fixed durations. Read those elapsed times alongside drops and paint latency. Lower CPU time with more dropped frames can indicate less completed work.

This was a shared CachyOS workstation with an AMD Ryzen AI Max+ 395, Radeon 8060S graphics and Qt 6.12.1. CPU frequency, GPU scheduling and memory pressure varied. The two Wayland datasets include Linux memory pressure before each trial. A low-priority compile ran on one CPU during part of the Qt Quick series. The media sample count is small, particularly for estimating tail latency. Differences of a few percent are inconclusive here.

## Workloads

- **Desktop** runs 12 rounds per build under Xvfb at 1280 × 800. The [fixtures and actions](../../guide.md#desktop-benchmarks) use a warm Btrfs cache. The harness samples filename and item-count pixels in the KDE layout and alternates which build goes first. Nine of the ten pairs of warm-up screenshots were pixel-identical. The remaining difference was a 1 × 18 px cursor in the filter field. All filename rows and count regions matched. The launch clock includes process startup.
- **Memory** runs five rounds with fresh profiles on a private Xvfb display. Binary 1 is the reference and binary 2 is the candidate. The [memory test](../../guide.md#measure-memory-use) reads the GUI process after settling. PSS apportions shared pages, USS counts private pages and RSS counts resident pages in full. The measurements exclude peak scanner usage and dedicated GPU memory.
- **Qt Quick** runs five rounds on each of Vulkan, OpenGL and software with the same 60 Hz virtual KWin display. The 10,000-file test uses the real scanner. The million-row test generates shuffled metadata in memory and includes generation and sorting. First and complete rows are sampled at frame swaps. After 500 ms of settling and one second idle, the probe measures 120 frames during a 4,356 px scroll. Submission measures Qt synchronization and render recording, excluding GPU completion and presentation waits.
- **Media** runs three rounds per mode in the standard Qt Widgets window under KWin. The initial listing clock starts just before Qt application construction. Readiness starts on selection or switching to grid view. The grid checks for cached thumbnails with no pending requests. Video waits for the preview and a paint. Image readiness requires a decoded image. CPU time covers playback or 120 scroll or resize inputs at 50 Hz. The 4K H.264 clip has 300 frames and no audio. Off decoded in software. Auto used VA-API with a copy to system memory. The OpenGL mode used VA-API directly.
- **Image fixtures** include 80 hard links to one JPEG and a second grid with independent files containing identical compressed bytes. The latter cannot use inode reuse. The JPEG microbenchmark decodes the same source 96 times at 192 × 108 with no thumbnail cache. The standalone FFmpeg hardware experiment in the [earlier rendering study](../rendering.md) runs outside Portiko.

## Reproduce

Use the [build requirements](../../../INSTALL.md#requirements-and-storage), [GPU dependencies](https://github.com/artes-dev/portiko/blob/354f217/docs/quick.md#run-from-a-checkout) and [desktop benchmark tools](../../guide.md#reproduce-the-comparison), plus KWin, FFmpeg, libmpv and Python 3. Run from a clean candidate checkout. The two builds need separate directories so their workers load the correct libraries. The Wayland wrapper starts its own virtual compositor inside the private D-Bus session.

```sh
base="$(pwd)/../portiko-reference"
git worktree add --detach "$base" 91651ee
make -C "$base" all gpu-probe build/render-benchmark
make all gpu-probe build/render-benchmark
out=build/benchmark/comparison
bash scripts/benchmark.sh --baseline "$base" --runs 12
python3 scripts/memory.py "$base/build/bloodfile" build/bloodfile --runs 5 --output "$out/memory.csv"
dbus-run-session -- bash scripts/benchmark_wayland.sh python3 scripts/benchmark_pair.py quick "$base" "$out/quick.json" --rounds 5
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py rendering "$base" "$out/rendering.json" --rounds 3
dbus-run-session -- bash scripts/benchmark_wayland.sh python3 scripts/benchmark_pair.py tails "$base" "$out/tails.json" --rounds 6
python3 scripts/benchmark_kde_report.py "$out"
git worktree remove "$base"
```

Check the reference PNGs before using results on another desktop. The pixel probes depend on the font, theme and layout. Keep those screenshots local since they can include mount labels. Run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde` to validate the published pairs and reproduce the tables and chart without launching the application.

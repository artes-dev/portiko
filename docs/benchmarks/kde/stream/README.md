# Streaming large directories

[Results and charts](results.md) · [Environment](environment.json) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](media.json) · [Directory worker](scan.csv)

**63 of 139 performance measurements reached the 30% goal.** Another 57 improved by less than 30%. The other 19 were unchanged or worse. All 30 checks passed. The largest desktop reductions came from sorting, filtering and navigating into large folders. Startup, idle window memory and video playback still have significant gaps.

This study compares the original KDE build at `91651ee` with `641e0a9` on CachyOS, Qt 6.12.1 and a Radeon 8060S. The comparison includes all changes between those commits, including [filters](../focus/README.md), [playback](../video/README.md), [image resizing](../resize/README.md), the scanner and a smaller Blood executable. The [previous study](../names/README.md) used different builds and a separate set of samples. The [Dolphin comparison](../../results.md) covers an earlier release.

The [score](results.md#progress-toward-the-30-goal) compares medians before rounding. A reduction of at least 30% means the new median is at most 70% of the reference. The five-second clip, paced input, display refresh intervals and counters starting at zero are correctness checks. Unpaced decode times and every variable application metric remain in the score. The worker timings and the grid of distinct photos are additional diagnostics.

## Desktop and GPU results

![Reduction in time to show filenames and item count across ten desktop tasks](desktop.svg)

Opening a 10,000-file folder from an existing window took **9.09 ms**, down from **15.40 ms**. Forward navigation, filtering, clearing the filter, hiding dotfiles and reversing the name sort also cut the time to show both names and counts by at least 30%. Back saved 29.3% with the count visible. Launching Portiko directly into the same folder saved 13.0%, and launching into a 100-file folder saved 4.9%.

The desktop test alternated the two builds for 20 pairs per action with a warm filesystem cache on Btrfs. Each 1,280 × 800 window ran on a private Xvfb display. The probe recorded the first frame matching the filenames and the first matching both filenames and the count. All ten pairs of full-window reference screenshots matched pixel for pixel.

The [Qt Quick comparison](results.md#qt-quick-startup-in-ms) used a private 60 Hz KWin display. With 10,000 real files, Vulkan startup fell from 225.71 to 162.45 ms (28.0%) and OpenGL from 185.24 to 140.53 ms (24.1%). The million-row test generates records in memory. Those launch times fell by more than 83% on all three renderers.

The five real-folder Vulkan launches ranged from 108 to 378 ms on the candidate. The first OpenGL launch on the reference took 890 ms. All samples are included. These medians can vary with the driver and system load.

All 60 scroll runs delivered 120 frames and covered 4,356 pixels. Median frame submission cost fell by 39–48%. The 95th percentile reached the 30% target in five of the six workloads. Vulkan on the real folder saved 25.1%. The refresh clock limits how quickly frames appear on screen, so submission time describes CPU work during scrolling.

## Memory in the desktop window

With 100,000 files open, private memory fell **40.7%** (22.17 to 13.14 MiB) and proportional memory fell **32.9%** (27.32 to 18.32 MiB). Total resident memory fell **14.5%**. The empty window saved only 0.01 MiB of private memory and used 0.22 MiB more resident memory.

The [five paired memory trials](memory.csv) used separate copies of the executables and libraries. Binary 1 is the reference and binary 2 is the candidate. The test measures the settled GUI after its worker exits. USS counts private pages, PSS adds a proportional share of shared pages and RSS counts all resident pages in full. Dedicated GPU allocations are outside this measurement.

This fixture uses empty files with equal-length names, which benefit from [shared prefixes and suffixes](../names/README.md). The timed desktop fixture has names of different lengths. The memory test also scrolled a grid of 512 copies of one PNG at 256 px, returned to Details and then opened an empty folder. After the last step, proportional memory was 18.20 MiB, down from 22.92 MiB.

## Previews and thumbnails

![Reduction in time until visible grid thumbnails were ready](grid.svg)

Each workload ran five paired rounds. The raster grid showed visible thumbnails **73.0% sooner** with independent copies of one photo. The [distinct-image control](results.md#distinct-image-control) used 81 different 4K images and saved **37.2%** on raster and **34.6%** on OpenGL. The standalone 96-image JPEG decode loop does no sharing. Its elapsed time improved just 1.2%.

While dragging the Inspector divider, raster CPU time fell 43.8% and the 95th percentile from input to paint fell 40.5%. After closing the panel, proportional memory was 35.50 MiB, up from 30.85 MiB. The corresponding OpenGL memory rose from 61.26 to 65.25 MiB.

Automatic video preview showed the first frame in **97.28 ms**, down from **146.15 ms**. Playback used 21.0% less CPU time. All 30 playback trials ran for at least five seconds. Both builds played without dropped frames in Automatic and Off.

Explicit OpenGL showed the first frame sooner but used 5.2% more CPU time. Its median renderer drops rose from five to eight. [All five rounds](results.md#video-playback-by-round) ranged from zero to ten renderer drops on both builds. Neither decoder dropped frames. This regression counts against the target.

## What changed in the scanner

Portiko used to collect every filename before it could send the first 256 entries to the window. The Blood worker now reads directory records in 16 KiB chunks, asks Linux for metadata using each name directly in its buffer and emits the first 256 records as soon as they are ready.

For the rest of a large folder, up to eight workers fetch metadata while one reader fills the next batch. Each batch holds at most 16 input chunks. Only the main thread writes the results, in directory order. Short scans avoid starting the worker pool. Recursive search still uses its original traversal and hit limit.

With 100,000 files, [the first 256 records](results.md#directory-worker) reached the pipe reader in **0.93 ms**, down from **8.82 ms**. The whole scan finished in **16.30 ms**, down from **33.12 ms**. Total CPU time rose **7.0%**. At 10,000 files, elapsed time fell 22.3% and CPU time rose 20.0%. On a machine with fewer cores, or on a slow mount, extra concurrency might help less.

The new worker used 2.49 MiB of private memory halfway through 100,000 entries and 2.50 MiB at 200,000 entries. The reference used 5.05 and 8.06 MiB respectively. The window still holds a growing model of filenames and metadata.

### Measuring the worker

[Each scan](scan.csv) used the same directory of empty files with fixed-width names such as `file-000000.txt`. Every output stream had to match the reference byte for byte, including order, names, timestamps, sizes and types. The first pair warmed the cache. The builds then alternated going first for 20 measured pairs per size.

The timer starts before launching the worker. The reader marks the first 256 complete records, then drains the pipe and waits for exit. CPU time sums user and kernel time across all worker threads. In five separate pairs per large directory the reader paused for 30 ms halfway through the stream and sampled `/proc/<pid>/smaps_rollup` with the worker still running. These snapshots measure memory while the pipe is blocked. They exclude the GUI and do not measure peak usage.

## Reproducing the comparison

Use the [build dependencies](../../../guide.md#building-from-source) and a Linux session with KWin, Xvfb and working Vulkan and OpenGL drivers. The application study runs on private displays. The worker test creates up to 200,000 temporary files on the filesystem containing its output directory.

```bash
set -e
mkdir -p build
run=$(mktemp -d -p "$PWD/build")
git worktree add --detach "$run/base" 91651ee
git worktree add --detach "$run/candidate" 641e0a9
bash scripts/benchmark_kde.sh "$run/base" "$run/candidate" "$run/results"
python3 scripts/benchmark_scan.py "$run/base/build/bloodfile" \
    "$run/candidate/build/bloodfile" "$run/results/scan.csv"
python3 scripts/benchmark_kde_report.py "$run/results"
python3 scripts/benchmark_kde_report.py --check "$run/results"
echo "Results in $run/results"
```

Review the paired desktop images in `$run/candidate/build/benchmark/comparison` before removing both checkouts with `git worktree remove`. Keep these local because they can include mount labels.

To verify the published tables and charts, run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/stream`. Add `--require-goal` for a failing exit status and the list of any shortfalls. Both commands use the recorded samples and do not launch Portiko.

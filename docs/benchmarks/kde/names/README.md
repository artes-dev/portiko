# Memory and performance in large folders

[Results and charts](results.md) · [Environment](environment.json) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](media.json) · [Directory model](metadata.csv)

**60 of 139 performance measurements reached the 30% goal.** Another 54 improved by less than 30% and 25 stayed the same or got worse. All 30 separate checks passed. Two memory measurements crossed the goal compared with the previous study. Filtering and resizing improved less, leaving the overall count unchanged.

Every application measurement compares the original KDE build at `91651ee` with `489b375`. The [previous comparison](../scroll/README.md) measured both sides separately at an earlier revision. The [Dolphin results](../../results.md) use a different application release.

## How filename storage changed

When at least 4,096 filenames have the same length and share at least four bytes at the start or end, Portiko can store the common parts just once. For example, the files `photo-001.jpg` and `photo-002.jpg` differ only in their last digit before the extension. In a whole folder of similarly named photos, the middle part of each name can be much smaller than the filename.

The desktop and Qt Quick views use the same model. Sorting by name can compare just the variable bytes. Searching, displaying a name, selecting a file and editing its extension use the full name. The optimization applies to ASCII names up to 128 bytes. Variable-length names, Unicode and small folders keep the existing storage format.

## Qt Quick

All three renderers used at least 30% less resident memory on the synthetic million-row workload. This case uses eight-digit numbers followed by `.txt` with a shuffled order, consecutive sizes and constant timestamps. It measures model generation and sorting in memory and excludes filesystem scanning. With 10,000 real files, resident memory fell by 13.0–19.3%.

| Renderer | 10,000 files, all rows (ms) | 10,000 files, median submission (ms) | One million rows, all rows (ms) | One million rows, RSS (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Vulkan | 189.91 → 105.24 | 0.461 → 0.248 | 1,193.97 → 188.00 | 214.11 → 137.46 |
| OpenGL | 183.62 → 121.74 | 0.369 → 0.171 | 1,158.27 → 208.43 | 246.26 → 171.38 |
| Software | 160.56 → 80.78 | 1.227 → 0.605 | 1,125.36 → 175.30 | 187.46 → 111.53 |

Each of the 60 runs scrolled 4,356 pixels over 120 measured frames on a private 60 Hz KWin display. The candidate rendered zero frames during every idle second. Its highest 95th percentile frame interval was 17.95 ms.

Median frame submission time fell by at least 40% in all six workloads. This measures synchronization and recording, excluding the wait for presentation. The 95th percentile missed the goal for both Vulkan workloads and the OpenGL million-row workload. The [previous session](../scroll/results.md#qt-quick-frame-submission-in-ms) had different misses, including OpenGL on the real folder. The results vary between sessions.

## Desktop

The test opened 1,280 × 800 windows on a private Xvfb display with a warm filesystem cache. The ten full-window screenshot pairs matched pixel for pixel. For each action, the probe timed when the filenames matched and when both the filenames and item count matched.

![Median time to display the names and count, by desktop action](desktop.svg)

Four tasks cut the median time to show names and count by at least 30%. Entering the large folder took 10.24 ms, down from 15.18 ms. Forward took 10.13 ms, down from 15.01 ms. Hiding dotfiles took 32.2% less time. Reversing the name sort took 2.75 ms, down from 5.85 ms.

Clearing the filter saved 30.3% on filenames alone and 29.9% with the count. Filtering saved 23.0% with the count. Small-folder startup improved only 4.9%. The large desktop timing fixture has names of different lengths, so the common-name optimization does not apply to that workload.

## Desktop memory

The 100,000-file test uses empty files with names like `2026-12-31_record_000123.txt`. Proportional memory (PSS) fell **34.3%**, from 27.54 to 18.10 MiB. Private memory (USS) fell **41.7%**, from 22.63 to 13.20 MiB. Total resident memory (RSS) fell 14.9%, from 61.01 to 51.91 MiB.

The empty window started with 0.10 MiB more private memory. After opening the large folder and returning to the empty window, it retained 0.07 MiB more than the reference. The 256 px thumbnail grid used 36.2% less private memory and 29.3% less proportional memory. That test uses 512 independent copies of one PNG, which allows sharing. Each trial scrolled 38 rows and checked that the selection reached `0114.png`.

In [memory.csv](memory.csv), binary 1 is the reference and binary 2 is the candidate. Each used a separate copy of its executable, plugins and libraries. Measurements cover the settled GUI process, excluding scanner peaks and dedicated GPU allocations. PSS apportions shared pages, USS counts private pages and RSS counts every resident page in full.

## Model memory and packing cost

The [standalone control](metadata.csv) compares the model before and after the filename change (`15eb5aa` → `489b375`). It times construction of one million rows, packing and name sorting in the same process. The test then checks every size, both timestamps, every full filename and its position in the sorted result. The table uses six paired rounds per profile, excluding round zero.

| Input | Packing (ms) | Sort (ms) | Build through sort (ms) | Peak RSS (MiB) | RSS after sort (MiB) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Constant timestamps | 0 → 7.15 | 29.94 → 24.24 | 88.63 → 91.37 | 29.93 → 26.71 | 26.89 → 25.93 |
| Constant creation time | 0 → 7.22 | 28.95 → 24.15 | 89.85 → 92.93 | 29.89 → 26.72 | 26.88 → 25.93 |
| Regularly increasing timestamps | 0 → 7.20 | 30.56 → 24.04 | 90.63 → 93.38 | 29.87 → 26.88 | 26.89 → 25.94 |
| Mixed name lengths, sizes and times | 0 → 0 | 56.20 → 59.10 | 127.16 → 129.06 | 51.68 → 52.14 | 49.08 → 49.11 |

On fixed-width input, peak RSS fell about 3 MiB despite temporarily holding both the original and shortened names. The first sort saved 4.8–6.5 ms but packing took about 7.2 ms. Building and sorting the model together took 2.7–3.1 ms longer. The mixed control skipped packing. It used about the same resident memory after the sort and took 1.9 ms longer to build and sort. These isolated model timings are separate from the application score.

## Thumbnails and image resizing

The raster grid loaded visible thumbnails 42.9% sooner with 81 distinct 4K images. That is a smaller saving than the 74.2% measured with independent copies of one image. The OpenGL grid reduced 95th percentile paint latency by at least 81.8% in all three cases. Its active proportional memory rose 2.5% with distinct images.

![Time to load visible thumbnails with hard links, copies and distinct images](grid.svg)

The standalone test decoded all 96 JPEG thumbnails without sharing. Elapsed time fell 2.1%, from 338.02 to 330.84 ms. During raster photo resizing, CPU time fell 38.5% and 95th percentile paint latency fell 28.2%. Five of the nine initial folder display timings in the preview and grid tests got slower.

## Video playback

All 30 plays of the five-second 4K clip ran to completion. One OpenGL run per build took about 5.27 seconds. Neither decoder dropped frames in any mode. Software and automatic rendering also had no renderer drops. OpenGL dropped 1, 3, 5, 3 and 1 frames on the reference and 6, 2, 0, 1 and 0 on the candidate. Since the reference median was positive, the [per-round measurements](results.md#video-playback-by-round) count toward the goal. The median fell from three to one, with intermittent stutter on both builds.

Software previews opened 48.6% sooner and automatic previews opened 43.6% sooner. Their CPU time changed less than 1%. OpenGL preview readiness improved 26.5%, CPU time fell 21.4% and proportional memory during playback fell 44.0%, from 198.88 to 111.32 MiB.

## Verification

`make check` passed, including the Blood tests, directory model checks, file operations and all published benchmark reports. `make gpu-check` verified software rendering, drag and drop, rename, navigation and folder switching. The hardware checks passed on Vulkan and OpenGL at 100% and 130% scale. They compare the full window with row grouping enabled and disabled at seven scroll positions, including a long jump and a return across a boundary. They also check that keyboard selection stays visible.

```sh
make check
make gpu-check
make gpu-hardware-check
QT_SCALE_FACTOR=1.3 make gpu-hardware-check
```

## How to reproduce the comparison

Use the [build requirements](../../../../INSTALL.md#requirements-and-storage), [Qt Quick dependencies](https://github.com/artes-dev/portiko/blob/354f217/docs/quick.md#run-from-a-checkout) and [desktop test tools](../../../guide.md#reproduce-the-comparison), plus KWin, FFmpeg with libx264, libmpv, Vulkan and OpenGL. The tests start private Xvfb and Wayland displays. Keep the machine otherwise idle.

From the repository root at a revision containing this report, run the following in Bash. The runner builds two clean worktrees and writes a fresh report. The metadata diagnostic compiles the same test against the two versions of the directory model.

```bash
set -e
run=$(mktemp -d)
git worktree add --detach "$run/base" 91651ee
git worktree add --detach "$run/candidate" 489b375
bash scripts/benchmark_kde.sh "$run/base" "$run/candidate" "$run/results"
bash scripts/benchmark_metadata.sh 15eb5aa 489b375 --publish > "$run/results/metadata.csv"
python3 scripts/benchmark_kde_report.py --check "$run/results"
echo "Results in $run/results"
```

Check the reference screenshots in `$run/candidate/build/benchmark/comparison` before removing the two worktrees with `git worktree remove`. Fonts and theme affect the probe coordinates. Keep screenshots local since they can show mount names.

To validate the published tables and charts without launching either build, run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/names`. Add `--require-goal` to list unmet targets and return a failing exit status if any measurement misses 30% or a correctness check fails.

### Counting results

Builds alternate going first. Each desktop task has 20 measured pairs. Each memory, Qt Quick and media workload has five. The report compares unrounded medians, with a 30% reduction requiring a candidate value at most 70% of the reference. Filenames and counts have separate clocks even if they appear in the same frame.

The five-second playback duration, paced input stream, 60 Hz display intervals and zero-baseline counters are checks. All variable measurements from the original application suite count toward the goal, including unpaced JPEG elapsed time, CPU, paint latency, frame submission and all three memory measures. The separate model and distinct-image controls describe where the optimizations apply. Small differences can change sign between runs on this shared workstation.

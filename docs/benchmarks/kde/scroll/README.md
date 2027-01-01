# Directory listings and scrolling on KDE

[Full results](results.md) · [Test machine](environment.json) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](media.json) · [Directory model](metadata.csv)

**60 of 139 performance measurements reached the 30% goal.** Another 52 improved by less than 30% and 27 stayed the same or got worse. All 30 separate checks passed. The biggest remaining gaps include process startup, resident memory, video CPU time and standalone JPEG decoding.

Every application workload compares the KDE reference at `91651ee` with `deaf30a`. The [previous study](../panels/README.md) tested changes as they landed. This run measures the combined effect using one candidate from start to finish. These figures compare two Portiko builds. The [Dolphin comparison](../../results.md) used an older release.

## Desktop

Entering a folder with 10,000 visible files, moving forward to it and reversing the name sort took less time in **all 20 pairs**. The median time to display both filenames and count fell by 33.4%, 33.4% and 49.5% respectively. Clearing the filter and hiding dotfiles also reached the 30% target.

![Time until filenames and item counts matched the reference image](desktop.svg)

Filtering displayed matching names 30.4% sooner. Including the updated count brought that saving to 29.5%. Back saved 19.2% and showing dotfiles saved 28.6%. Launching directly into the large folder took 63.87 ms, down from 76.64 ms. Launching into a 100-file folder saved only 4.3%.

All ten full-window reference screenshots matched pixel for pixel across builds, including the filter field and item count. The benchmark compares two screen regions after each action in a 1,280 × 800 window on a 1,440 × 920 Xvfb display. The files were already in the filesystem cache.

## Qt Quick

The Vulkan and OpenGL details views keep three extra rows around the viewport. As the window scrolls, the margins above and below it change together. This lets the renderer reuse row geometry until the next three-row boundary without changing the visible scroll position. The grid and software renderer keep their own paths.

| Renderer | Display 10,000 files | Display one million synthetic rows | Median submission for 10,000 files | 95th percentile submission for 10,000 files |
| --- | ---: | ---: | ---: | ---: |
| Vulkan | 188 → 119 ms | 1,198 → 190 ms | 0.502 → 0.245 ms | 0.735 → 0.511 ms |
| OpenGL | 185 → 123 ms | 1,185 → 234 ms | 0.350 → 0.180 ms | 0.574 → 0.416 ms |
| Software | 165 → 83 ms | 1,147 → 175 ms | 1.142 → 0.545 ms | 1.572 → 0.894 ms |

Each complete listing arrived at least 33.6% sooner. Submission measures Qt synchronization and recording, excluding the wait for presentation. Three submission measurements missed the goal. OpenGL saved 27.6% at the 95th percentile on real files and 22.2% on synthetic rows. Vulkan saved 26.6% at the median on synthetic rows.

All 60 trials scrolled 4,356 pixels across 120 measured frames. The candidate rendered zero frames in the idle second of every trial. Its highest 95th percentile frame interval was 17.83 ms on the 60 Hz virtual display. The synthetic test builds a model in memory. Its timing excludes scanning a million files on disk.

## Memory

With 100,000 empty files open, private memory (USS) fell 30.5%, from 22.21 to 15.43 MiB. Proportional memory (PSS) fell 24.8%. Counting all resident pages in full (RSS), the reduction was 11.0%. The empty window started with slightly more memory than before, including 12.29 MiB of private pages versus 12.19 MiB.

The image grid used 36.6% less private memory and 29.5% less proportional memory. This test uses 512 independent copies of one PNG. Portiko can share pixels when encoded contents match. In every trial the grid scrolled 38 rows at 256 px and the selection reached `0114.png`. After navigating away, PSS fell from 23.16 to 18.28 MiB.

The [samples](memory.csv) cover the settled desktop process on Xvfb. They exclude scanner peaks and dedicated GPU memory. Binary 1 is the reference and binary 2 is the candidate. Both ran from separate copies of their executables, libraries and plugins. This avoids sharing those library pages with other Portiko windows.

## Directory model

Both frontends now store the first value and step of each regular block of up to 256 filename offsets, sizes and timestamps. If a value breaks that pattern, only its column in that block expands. The name sort reuses one byte per row while distributing entries and can skip offset lookups for fixed-width names.

The [standalone model test](../../../../tests/metadata_benchmark.cpp) compares the header immediately before and after this change (`129fbb4` → `191a49b`). Each process builds a million rows, sorts their names and reads back the sizes and both timestamps in sorted order. All four profiles produced matching checksums. The table uses six measured pairs per profile and excludes round zero.

| Input | Append (ms) | Sort (ms) | Read and verify (ms) | Peak RSS (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Both timestamps constant | 62.31 → 62.28 | 57.44 → 29.16 | 7.73 → 3.84 | 36.44 → 29.83 |
| Only creation time constant | 64.12 → 62.35 | 61.07 → 29.78 | 9.42 → 3.84 | 40.40 → 29.98 |
| Both timestamps increase regularly | 64.89 → 61.66 | 59.68 → 29.60 | 10.94 → 3.87 | 44.32 → 29.64 |
| Mixed lengths, sizes and timestamps | 66.53 → 70.29 | 67.71 → 55.35 | 13.43 → 10.68 | 51.23 → 51.74 |

The first three inputs use equal-length names and steadily increasing sizes. Sorting took about half as long. With irregular data, sorting saved 12.36 ms, but populating the model took 3.76 ms longer and peak RSS grew by 0.51 MiB. Real folders vary in how much they can compress.

## 4K video playback

All 30 measured plays of the 300-frame H.264 clip ran for 5.014–5.036 seconds. The decoder reported no dropped frames. Only the OpenGL renderer dropped frames. It dropped 5, 1, 5, 0 and 2 on the reference and 0, 0, 4, 1 and 2 on the candidate. The median fell from two to one. Since the reference median was positive, this counter contributes to the performance score. The [per-round counts](results.md#video-playback-by-round) show the remaining stutter.

| Mode | First preview (ms) | Process CPU (ms) | Active PSS (MiB) | PSS after closing (MiB) |
| --- | ---: | ---: | ---: | ---: |
| Software | 124.68 → 61.91 | 4,859 → 4,910 | 226.85 → 188.13 | 82.36 → 73.55 |
| Automatic | 142.86 → 83.37 | 3,051 → 2,936 | 246.88 → 187.92 | 169.33 → 101.99 |
| OpenGL | 436.18 → 332.15 | 447 → 334 | 200.13 → 112.62 | 141.47 → 95.92 |

Both builds used VA-API with frame copies in automatic mode and direct VA-API in OpenGL mode. OpenGL used 43.7% less PSS during playback and 32.2% less after closing the Inspector. Its CPU time improved 25.1%. Both OpenGL previews took longer to start than in the [previous session](../panels/README.md#4k-video-playback). Results vary with driver and workstation load.

## Thumbnails and image resizing

Switching to the raster grid took 20.00 ms to load the visible thumbnails in a folder of 81 different 4K images, down from 36.84 ms. With separate copies of the same photo, the time fell from 34.73 to 9.23 ms. The chart separates hard links, copies and distinct frames because only the first two can reuse decoded images.

![Time to load visible thumbnails across three image sets and two rendering modes](grid.svg)

OpenGL grid input-to-paint latency at the 95th percentile fell by at least 83.5% across the three folders. Distinct images on OpenGL used 2.7% more proportional memory during the scroll. Resizing a photo on the raster path used 37.5% less CPU time and reduced 95th percentile paint latency by 33.8%. On OpenGL that latency rose from 0.90 to 0.96 ms.

The standalone JPEG test decodes all 96 thumbnails without sharing. It took 333.61 ms, up from 330.52 ms. The [full results](results.md) include initial folder display, preview readiness, CPU, paint latency and proportional memory before, during and after each task.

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
git worktree add --detach "$run/candidate" deaf30a
bash scripts/benchmark_kde.sh "$run/base" "$run/candidate" "$run/results"
bash scripts/benchmark_metadata.sh 129fbb4 191a49b > "$run/results/metadata.csv"
python3 scripts/benchmark_kde_report.py --check "$run/results"
echo "Results in $run/results"
```

Check the reference screenshots in `$run/candidate/build/benchmark/comparison` before removing the two worktrees with `git worktree remove`. Fonts and theme affect the probe coordinates. Keep screenshots local since they can show mount names.

To validate the published tables and charts without launching either build, run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/scroll`. Add `--require-goal` to list unmet targets and return a failing exit status if any measurement misses 30% or a correctness check fails.

### Counting results

Builds alternate going first. Each desktop task has 20 measured pairs. Each memory, Qt Quick and media workload has five. The report compares unrounded medians, with a 30% reduction requiring a candidate value at most 70% of the reference. Filenames and counts have separate clocks even if they appear in the same frame.

The five-second playback duration, paced input stream, 60 Hz display intervals and zero-baseline counters are checks. All variable measurements from the original application suite count toward the goal, including unpaced JPEG elapsed time, CPU, paint latency, frame submission and all three memory measures. The separate model and distinct-image controls describe where the optimizations apply. Small differences can change sign between runs on this shared workstation.

# KDE performance after icon and thumbnail changes

[Results and chart](results.md) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Rendering](rendering.json) · [OpenGL grid](glgrid.json) · [Environment](environment.json)

**42 of 139 variable measurements reached the 30% goal.** Another 71 improved by less than 30% and 26 stayed flat or got worse. All 30 checks for timing and zero counters passed.

We compared `401f293` with the KDE reference `91651ee` on the same CachyOS workstation. After finding extra CPU work in the OpenGL grid, we changed its allocation policy at `62b22ab` and reran both affected workloads against the same reference. See the [previous study](../compact/README.md) for the compact filename implementation and the original grid memory regression.

## Desktop results

Median time to display both filenames and item counts fell in all ten tasks. **Five met the 30% goal** in this comparison. All ten pairs of warm-up screenshots matched pixel for pixel.

- Entering the large folder took 10.29 ms, down from 16.32 ms. Forward improved by 40.2% and Back by 16.8%.
- Filtering took 2.80 ms, down from 4.72 ms. Clearing the filter saved 29.96%, just under the target. Reversing the name sort saved 37.7%.
- Hiding dotfiles took 31.3% less time and showing them took 26.5% less. Launching with 100 or 10,000 files saved 6.2% and 14.2%, respectively.

With 100,000 files open, proportional memory fell from 28.51 to 23.61 MiB (17.2%). After returning from the 256 px thumbnail grid to the details view, it fell from 25.10 to 19.57 MiB (22.1%). Private memory at that point fell 28.5%. An empty window used 18.52 MiB of proportional memory, up from 18.44 MiB.

## Qt Quick

All six workloads displayed a complete listing at least 30% sooner. The first visible rows and the full listing arrived in the same frame at the median. The tables count those two timings separately.

- For 10,000 real files, Vulkan went from 192 to 111 ms, OpenGL from 181 to 125 ms and software rendering from 166 to 89 ms. Both GPU backends went from seven idle frames to zero during the one-second observation.
- With a million synthetic rows, the time saved ranged from 75.7% to 81.2%. Proportional memory fell by 33.9% to 39.6%. This workload generates file records in memory and includes sorting.
- Frame submission improved less. On Vulkan with real files, the median fell from 0.248 to 0.237 ms and the 95th percentile from 0.589 to 0.512 ms. OpenGL with a million rows was essentially unchanged. No frame submission or resident memory measurement met the 30% goal.

The Qt Quick implementation is the same as in the previous study. Differences between those runs and these reflect run-to-run variation. The changes below apply to the standard desktop window.

## Media and thumbnails

All nine preview and thumbnail readiness measurements cleared 30%. These times start when selecting the item or switching to grid view. The separate initial window timings missed the target in every mode.

- The raster grid was ready in 8.87 ms with hard links to the same photo, down from 33.40 ms. With independent copies, it took 19.97 ms, down from 33.79 ms. Proportional memory after closing the independent-copy grid fell from 35.53 to 30.97 MiB. The corresponding figure for hard links rose from 31.70 to 33.16 MiB.
- OpenGL cut the 95th percentile input-to-paint time from 12.95 to 2.11 ms on the hard links and from 13.21 to 2.01 ms on the copies. Process CPU time fell 23.8% and 0.7%, respectively. Active proportional memory for the copies rose 2.3% to 70.04 MiB. Raster image resizing used 37.8% less CPU time and its 95th percentile paint latency fell 34.2%.
- The thumbnail decoder still reads and decodes each file in the standalone 96-decode test. Elapsed time improved 2.4%. The grid's hard-link reuse does not apply to this test.
- All five-second clips played to completion. Software and automatic video playback had zero dropped frames. OpenGL preview readiness fell from 470 to 274 ms, but CPU time rose 11.8%. Both builds dropped seven frames in total across three OpenGL runs. The median rose from one to three frames. This is a scored miss because the reference median was above zero.

In [six more pairs of OpenGL video trials](playback.json), five pairs had no drops. In the sixth pair the candidate dropped 12 frames and the reference dropped none. The candidate used 13.5% less CPU time at the median in this repeat. The [per-round numbers](results.md#opengl-video-follow-up) show the variation. We kept these pairs separate from the scored sample.

## Changes

The desktop details view now reuses a rendered KDE icon for adjacent rows with the same icon, size and scale. It clears the cached image on the next event loop pass. Fractional scaling uses the original paint path. Tests compare pixels against Qt's icon renderer at 100%, 125% and 200%, including changes of icon and size.

The first raster grid thumbnail request sets glibc’s memory mapping threshold to 256 KiB so that large temporary decoder buffers can be returned to the OS. OpenGL grids skip this adjustment. The setting affects later allocations in that process, including when switching from raster to OpenGL without restarting. Portiko leaves explicit allocator settings alone. Other C libraries and the standalone Qt Quick frontend keep their existing allocation behavior.

## Diagnostics

These checks informed the changes. Their numbers stay separate from the matched comparison above.

- **OpenGL scrolling.** A [three-build test](grid-allocations.csv) ran the reference, the previous implementation and the first allocator change in all six possible orders. Each build used its own shader cache. From `38d6c57` to `401f293`, median CPU time rose from 152 to 217 ms on links and from 178 to 240 ms on independent copies. Active proportional memory fell by about 3 MiB in each case. This led to the OpenGL exception in `62b22ab`. In a separate trace of one run per build on the copies, that change cut `mmap` calls from 1,569 to 1,415 and `munmap` calls from 375 to 223.
- **Empty windows.** We ran a [standalone Qt application](blank-window.csv) five times per mode. Each process constructed a `QApplication`, showed an empty 1280 × 800 `QWidget` or `QQuickView` and sampled its own memory one second later, with no Portiko code or file model. On Xvfb the blank widget used 8.78 MiB of proportional memory and 30.82 MiB of resident memory. On Wayland it used 23.28 MiB of proportional memory, already above the roughly 22.4 MiB target for an initial listing. This gives context for the memory goals. Shared library usage and the number of window buffers can change between processes.
- **JPEG decoding.** A [separate comparison](jpeg-diagnostic.csv) repeated the 96 image decodes with libjpeg-turbo 3.2.2. After a warm-up, we alternated the order over five rounds. Reading from memory, reusing the decoder and output buffer, decoding at one-eighth scale and applying Qt's smooth resize took 306 ms versus 329 ms for the normal Qt file path. The resulting thumbnail matched on this fixture. Omitting even the resize took 297 ms and produced no finished thumbnail. The application keeps its existing decoder.
- **Window startup.** A [20-run diagnostic](qt-start.csv) measured the Blood launcher and a minimal desktop library linked against the same Qt libraries in the benchmark’s Xvfb environment. The probe read the monotonic clock on entry to `bf_run` and right after constructing `QApplication`. It exited before creating the file manager window. Process launch through Qt initialization took a median 37.83 ms, including 29.92 ms inside the constructor. The diagnostic library is smaller than the real one. This estimates startup overhead and does not establish an absolute minimum.
- **Thumbnail memory.** Two [four-pair checks](grid-memory.csv) used independent JPEG copies in the raster grid. We compared the reference first with `38d6c57`, then with the allocation change at `6ac6c29`. The median active proportional memory fell from 33.73 to 31.06 MiB across the two candidates. The reference was near 32.04 MiB in both sessions. After closing the grid the candidates used 33.76 and 31.12 MiB. The separate `/proc` samples taken about 3.04 seconds into each run help explain the variance. The worker heap estimate sums the proportional memory of anonymous writable mappings aligned on 64 MiB boundaries on this machine. This is a diagnostic proxy for glibc arenas. Its median fell from 4,754 to 2,180 KiB. The shared-memory column covers Wayland buffers. Holding one more window buffer added 4,000 KiB in some runs.

## Reproduction

Follow the [original workloads and commands](../README.md#reproduce) at `401f293` with `--runs 20` for the desktop suite. Omit the separate `tails` follow-up. The other suites use five memory rounds, five Qt Quick rounds per backend and workload, and three rendering rounds. The four suites ran sequentially with disposable profiles. Compare each build with its paired reference because workstation load varied across sessions.

Keep the reference checkout and use the current `scripts/benchmark_pair.py` and `scripts/benchmark_kde_report.py` for the additional trials. Run the playback repeat at `401f293`. Then build the OpenGL change at `62b22ab` and repeat both OpenGL grid workloads. Every measurement for those workloads uses the new six pairs, including the references. The [original three pairs](results.md#earlier-opengl-grid-trials) remain available for comparison.

```sh
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py playback "$base" "$out/playback.json" --rounds 6
# In the checkout with the OpenGL change
make all build/render-benchmark
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py glgrid "$base" "$out/glgrid.json" --rounds 6
python3 scripts/benchmark_kde_report.py "$out"
```

The [target breakdown](results.md#progress-toward-the-30-goal) covers all variable measurements. Frame cadence on the 60 Hz display, the duration of full video playback, and the duration of a fixed sequence of 120 inputs are pacing checks. A zero counter, including zero dropped frames, should stay at zero. The percentage goal still applies to frame submission time, input-to-paint latency, CPU time, memory, unpaced JPEG decoding and any nonzero counters.

Run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/paint` to validate the samples and generated report. Add `--require-goal` to list every miss and return a failure until all variable metrics clear 30% and all checks pass.

The checker validates the number of rows, scrolling distance, 120 frames, video completion and input stream in each run. It flags any nonzero candidate sample for counters with a zero baseline median. It also flags any candidate run where the median or 95th percentile frame interval is outside half to one and a half refresh periods on the 60 Hz display. The highest candidate 95th percentile was 17.56 ms.

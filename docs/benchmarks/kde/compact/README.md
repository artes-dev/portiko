# KDE performance with compact filenames

[Tables and chart](results.md) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](rendering.json) · [Environment](environment.json)

All suites compare Portiko `91651ee` with `38d6c57` on the same CachyOS workstation. Both builds use the KDE interface. The [original study](../README.md) and [filtering and layout follow-up](../followup/README.md) have separate measurements. They used earlier candidates, and even the baseline ran at different speeds across sessions.

## Desktop

All ten tasks had lower median latency. **Four met the 30% goal** for showing both filenames and the item count.

- Filtering 10,000 files fell from 4.88 to 2.84 ms. Reversing name order took 3.49 ms, down from 5.85 ms.
- Entering the large folder took 9.64 ms, down from 15.54 ms. Forward fell from 14.78 to 9.19 ms. Back, which returns to a much smaller folder, improved by 20.7%.
- Clearing the filter, showing dotfiles and hiding dotfiles took 28.5% to 29.3% less time. Two of these crossed 30% in the earlier study. Those small differences fall within the variation between runs.
- Starting a new process improved by 6.0% for the small folder and 17.4% for the large folder. Qt startup and window construction still account for much of the launch time.

The [results](results.md#desktop-latency-in-ms) also count how often each improvement repeated. For example, filtering was quicker in all 12 pairs. Nine pairs saved at least 30%. The desktop harness produced ten pixel-identical pairs of warm-up screenshots.

## Memory

With 100,000 files open, proportional memory fell from **28.90 to 23.44 MiB** (18.9%) and private memory fell from 23.36 to 17.89 MiB (23.4%). The empty window stayed near 18.4 MiB of proportional memory, and the image grid used 27.29 MiB in both builds. After browsing images and returning to an empty folder, proportional memory fell from 24.82 to 22.78 MiB.

These readings cover the settled GUI process. They exclude the scanner’s peak usage and any dedicated GPU memory. PSS apportions shared pages across processes, USS counts private pages and RSS counts every resident page in full.

## Qt Quick

The experimental frontend reached a complete listing at least 30% sooner on every backend. With 10,000 real files, startup fell from **185 to 111 ms** on Vulkan, 183 to 123 ms on OpenGL and 167 to 92 ms in software. Neither GPU backend submitted a frame during the idle second after that folder opened. The reference submitted a median of seven on each.

Generating, sorting and displaying a million synthetic rows took 79.2% to 81.2% less time. Proportional memory fell 33.4% to 39.3% in that test. These rows were generated in memory, so those numbers exclude filesystem I/O.

The time Qt spent submitting a frame fell by 9.1% to 31.4% across the six workloads. In the software renderer with 10,000 real files, it fell from 1.114 to 0.977 ms. At 60 Hz the 95th-percentile frame intervals changed by less than 1% on all backends.

## Media previews and thumbnails

Seven of nine preview and grid workloads reached the ready state at least 30% sooner. Automatic video preview fell from **148 to 87 ms**, and OpenGL video preview fell from 247 to 207 ms. Both builds played every five-second 4K clip without dropping frames in this session. CPU use for automatic video fell by 3.8%. Uncached JPEG decode time changed less than 1%.

A grid of independent copies opened 43.0% sooner with raster rendering and 32.0% sooner with OpenGL. For hard links to one image the reductions were 76.2% and 29.3%. Resizing a photo in the raster inspector used 40.2% less CPU. The 95th-percentile OpenGL resize latency rose from 0.95 to 1.03 ms.

There was a memory tradeoff. After closing the raster grid with independent copies, the median proportional memory rose from 32.05 to 37.47 MiB. Active memory was also higher at 33.64 MiB, up from 32.04 MiB. The grid test used 192 px images, a 500 ms settling period and three pairs on virtual Wayland. The separate desktop memory test used 256 px thumbnails and a longer wait under Xvfb. The two sets of figures describe different workloads. In a separate four-pair check, lowering the threshold for releasing memory after leaving the grid did not improve the result. The measured build retains its original threshold.

## What changed

Portiko stores short ASCII filenames in one byte per character. When a long or non-ASCII name arrives, it converts the existing names to UTF-16 in one pass. Each earlier byte becomes one code unit, so row offsets stay valid. Natural sorting and Unicode search use Qt's UTF-16 comparisons. Tests include a mixed directory, wide file sizes and Unicode letters that match ASCII under case folding.

Qt Quick keeps opaque backgrounds in software rendering and skips redundant base fills on the GPU. Five comparisons of the file view produced identical pixels across the layout and filename changes. These covered details, custom columns, grid and two Git layouts. Layout, split panes, tab handling, settings and slow-folder navigation passed on Vulkan and OpenGL under a private KWin session. The software-rendering interaction suite also passed under Xvfb.

## Reproduction

Use the [workloads and commands in the original study](../README.md#reproduce) at `38d6c57`, omitting its separate `tails` run. Use the report generator at the current checkout to include per-pair counts. We ran 12 desktop rounds, five memory rounds, five Qt Quick rounds per workload and backend, and three rendering rounds. The four suites ran sequentially with a warm filesystem cache and disposable profiles. The machine remained available for other work.

Positive percentages mean less time, memory or work. The report computes reductions from unrounded medians. A zero baseline has no percentage reduction. The virtual display targets a 16.67 ms frame interval, and the media test plays a fixed five-second clip. Those elapsed times indicate pacing. Frame submission time, CPU use, dropped frames and input-to-paint latency describe the work and responsiveness.

# Inspector and grid benchmarks

**Keep [Automatic](../guide.md#gpu-acceleration) selected on a busy workstation.** OpenGL reduced the time to repaint a photo during resizing, but opening the first photo took longer and used more memory. Forcing OpenGL hurt video playback and grid scrolling in this test.

## Results under memory pressure

Portiko `59b89b7` ran on CachyOS with an AMD Ryzen AI Max+ 395, Radeon 8060S, Mesa 26.3.3, Qt 6.12.1 and mpv 0.42.0. The test used a 1280 × 800 window, the Fusion style and a private KWin Wayland virtual display. Other applications were active. This run measures a busy machine. Idle-desktop performance remains unmeasured.

The [45 individual samples](rendering.json) include the decoder, renderer and system memory pressure before each run. The values below are medians. They measure different work from the [folder navigation tests](results.md).

### 4K video

Automatic used software in all five trials. Before each Automatic trial, the ten-second average for full memory stalls was between 16% and 23.25%. Off used the same playback path, so the difference between these two rows reflects run-to-run variability. OpenGL used VA-API in every trial.

| Video mode | Preview ready | Playback | CPU time | Output drops | PSS at end |
| --- | ---: | ---: | ---: | ---: | ---: |
| Off | 369 ms | 5.02 s | 5.45 s | 10 | 258.2 MiB |
| Automatic | 137 ms | 5.05 s | 5.19 s | 0 | 258.8 MiB |
| OpenGL video | 1,121 ms | 6.44 s | 7.03 s | 54 | 252.6 MiB |

- **Off** took 146–1,683 ms to prepare a preview. Output drops by trial were 14, 10, 0, 0, 20.
- **Automatic** took 126–327 ms to prepare a preview. Output drops by trial were 0, 0, 0, 5, 5.
- **OpenGL video** took 877–10,376 ms to prepare a preview. Output drops by trial were 79, 27, 34, 295, 54.

### Grid scrolling and photo resizing

| View | Ready | CPU time | P95 paint time | PSS at end |
| --- | ---: | ---: | ---: | ---: |
| Grid · Qt raster | 40 ms | 140 ms | 1.00 ms | 55.5 MiB |
| Grid · OpenGL | 5,956 ms | 339 ms | 13.42 ms | 117.8 MiB |
| Photo · Qt raster | 136 ms | 573 ms | 5.21 ms | 59.1 MiB |
| Photo · OpenGL | 5,734 ms | 1,109 ms | 0.82 ms | 115.5 MiB |

For 96 JPEG thumbnails, Qt's scaled decoder took **358 ms**. The separate VA-API pipeline with a frame download took **1,667 ms**. Portiko keeps thumbnail decoding in Qt.

The grid and photo rows include the cost of opening the first accelerated surface in **Ready**. The input test begins after the view loads. Photo resizing improved from 5.21 ms to 0.82 ms at the 95th percentile, but that gain came with higher CPU time and memory use.

## Before the automatic fallback

An earlier run on the same machine tested decoder selection before the automatic memory check was added. Linux reported sustained stalls, the workstation was swapping and other applications were active. Three rounds completed. In round four, the hardware decoder with frame copies exceeded the 15-second playback timeout. The table includes every completed round. These figures show behavior under contention and should not be treated as isolated throughput measurements.

| 5 s video | Median wall time | Median CPU time | Frames dropped by the output in each run |
| --- | ---: | ---: | --- |
| Software | 5.02 s | 5.42 s | 0, 0, 0 |
| VA-API with frame copies | 6.91 s | 5.27 s | 0, 0, 55 |
| VA-API with OpenGL | 6.05 s | 3.53 s | 59, 126, 1 |

[Raw stress samples](rendering-stress.json) include the grid, photo and JPEG trials. Lower CPU time can accompany missed frames. In Automatic mode, Portiko now checks the Linux [memory pressure metric](https://docs.kernel.org/accounting/psi.html) once when opening a video. It uses software if full stalls average at least 10% over ten seconds. The 10% threshold is a heuristic. These tests do not establish a precise crossover point.

## How to reproduce

Build from a source checkout with the [development dependencies](../../INSTALL.md#requirements-and-storage), Python 3.10+, FFmpeg with libx264 and a working graphical session. The benchmark opens temporary Portiko windows. Leave them visible and avoid interacting with them. Xvfb and the Qt offscreen plugin cannot measure a hardware path.

```sh
python3 scripts/benchmark_rendering.py --rounds 5 --output build/rendering.json
python3 scripts/benchmark_rendering.py --report build/rendering.json
```

For the optional JPEG comparison, add `--jpeg-device /dev/dri/renderD128` to the first command. Use a render node with VA-API support for baseline JPEG. The second command also works with the [recorded samples](rendering.json). Look at the reported renderer and decoder to check which paths ran. A requested mode can fall back on a different machine.

### Method

The harness uses Portiko's Qt window, the normal Blood CLI for worker processes, private settings and synthetic media. Each trial has a fresh process. One warmup per configuration is excluded. The order rotates each round and the Mesa shader cache is shared across trials. Results are medians of five runs.

- **Video** plays a silent 300-frame 3840 × 2160 H.264 test pattern at 60 fps. First preview time runs from selection until a paint with the player enabled. Playback timing starts after the paused preview settles and ends when mpv signals EOF. Drop counts come from mpv. Paint events can include redraws and do not count unique frames reaching the display.
- **Photo** resizes the Inspector splitter 120 times with a 4K JPEG selected. **Grid** scrolls 480 pixels down and back with 192 px thumbnails. The folder contains 81 names for the same JPEG and one video. Both tests target 50 input events per second. P95 is the 95th percentile from changing the widget to processing its next paint. This excludes compositor presentation and monitor latency.
- **CPU time** sums user and system time across threads in the Portiko process. It excludes separate processes, including the compositor. **Memory** is proportional set size (PSS) from `/proc/self/smaps_rollup`. Samples are taken after the initial list loads, at the end of the task with its preview or grid still open, and 500 ms after closing it. These are snapshots, not peak allocations or dedicated GPU memory.
- **JPEG experiment** processes 96 copies at 192 × 108. Portiko requests a reduced-size image from Qt. A separate FFmpeg pipeline uses VA-API decoding, downloads NV12 frames and scales them to BGRA on one filter thread. It reports FFmpeg's internal benchmark time. This compares two thumbnail pipelines with different scaling work. It cannot isolate the speed of the JPEG decoder itself.

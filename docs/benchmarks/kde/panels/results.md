# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

The [desktop timings](navigation.csv) and [memory](navigation-memory.csv) use 20 and five pairs respectively at [`b5b5755`](navigation.json). The [earlier desktop timings](samples.csv) are separate from the score.

[Earlier desktop memory](thumbnail-memory.csv), [grid and JPEG results](thumbnails.json) use five new pairs per workload at `f8787e9`. The [original memory](memory.csv) and [original rendering](rendering.json) samples are available for comparison.

Qt Quick results use [five new pairs for each of the six workloads](rows.json) at `9a369bf`. The [previous measurements](quick.json) at `21ba68f` are separate from the current score.

Video results use six new pairs per mode at `7904c10` after changing decoder settings. The original three pairs per mode at `21ba68f` appear below. Image resizing retains its original samples.

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 65.46 → 62.35 (+4.8%) | 65.49 → 62.38 (+4.7%) | 15/20 | 0/20 |
| Launch, 10,000 files | 75.54 → 64.51 (+14.6%) | 75.58 → 64.54 (+14.6%) | 20/20 | 1/20 |
| Enter large folder | 14.99 → 10.30 (**+31.3%**) | 15.02 → 10.33 (**+31.2%**) | 20/20 | 11/20 |
| Back | 5.70 → 4.56 (+20.1%) | 5.73 → 4.60 (+19.7%) | 18/20 | 5/20 |
| Forward | 14.71 → 10.27 (**+30.2%**) | 14.74 → 10.30 (**+30.1%**) | 19/20 | 9/20 |
| Filter | 4.89 → 2.89 (**+40.9%**) | 4.96 → 2.93 (**+41.0%**) | 19/20 | 16/20 |
| Clear filter | 3.50 → 2.39 (**+31.5%**) | 3.54 → 2.42 (**+31.6%**) | 20/20 | 14/20 |
| Show hidden | 3.78 → 2.71 (+28.4%) | 3.83 → 2.76 (+27.8%) | 20/20 | 8/20 |
| Hide hidden | 3.53 → 2.47 (**+30.0%**) | 3.56 → 2.50 (+29.8%) | 20/20 | 10/20 |
| Reverse name sort | 5.81 → 3.14 (**+45.9%**) | 5.85 → 3.19 (**+45.4%**) | 20/20 | 15/20 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 17.63 → 17.72 (-0.5%) | 12.13 → 12.22 (-0.7%) | 50.54 → 50.73 (-0.4%) |
| 100,000 files | 28.21 → 21.26 (+24.6%) | 22.66 → 15.73 (**+30.6%**) | 61.22 → 54.46 (+11.0%) |
| After large folder | 17.70 → 17.79 (-0.5%) | 12.19 → 12.25 (-0.5%) | 50.70 → 50.96 (-0.5%) |
| Image grid | 26.43 → 19.04 (+27.9%) | 20.85 → 13.45 (**+35.5%**) | 59.68 → 52.41 (+12.2%) |
| Back to details | 23.54 → 18.68 (+20.7%) | 17.97 → 13.10 (+27.1%) | 56.79 → 52.07 (+8.3%) |
| After images | 23.59 → 18.72 (+20.7%) | 18.02 → 13.15 (+27.0%) | 56.84 → 52.12 (+8.3%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 186.78 → 113.62 (**+39.2%**) | 186.78 → 113.62 (**+39.2%**) |
| 10k files · OpenGL | 187.40 → 121.96 (**+34.9%**) | 187.40 → 121.96 (**+34.9%**) |
| 10k files · Software | 167.34 → 82.55 (**+50.7%**) | 167.34 → 82.55 (**+50.7%**) |
| 1M synthetic · Vulkan | 1123.76 → 237.43 (**+78.9%**) | 1123.76 → 237.43 (**+78.9%**) |
| 1M synthetic · OpenGL | 1195.20 → 253.83 (**+78.8%**) | 1195.20 → 253.83 (**+78.8%**) |
| 1M synthetic · Software | 1120.33 → 209.60 (**+81.3%**) | 1120.33 → 209.60 (**+81.3%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.471 → 0.235 (**+50.0%**) | 0.761 → 0.503 (**+34.0%**) |
| 10k files · OpenGL | 0.349 → 0.202 (**+42.0%**) | 0.553 → 0.415 (+25.0%) |
| 10k files · Software | 1.153 → 0.579 (**+49.8%**) | 1.587 → 0.886 (**+44.2%**) |
| 1M synthetic · Vulkan | 0.445 → 0.300 (**+32.6%**) | 0.732 → 0.511 (**+30.2%**) |
| 1M synthetic · OpenGL | 0.336 → 0.249 (+26.0%) | 0.603 → 0.436 (+27.7%) |
| 1M synthetic · Software | 1.162 → 0.643 (**+44.7%**) | 1.585 → 0.980 (**+38.2%**) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 61.40 → 41.26 (**+32.8%**) | 150.96 → 126.12 (+16.4%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 76.86 → 57.20 (+25.6%) | 182.91 → 158.70 (+13.2%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 61.63 → 41.75 (**+32.3%**) | 124.37 → 100.02 (+19.6%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 124.45 → 64.62 (**+48.1%**) | 213.84 → 149.32 (**+30.2%**) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 139.67 → 81.39 (**+41.7%**) | 245.95 → 182.86 (+25.7%) | 0.00 → 0.00 |
| 1M synthetic · Software | 124.42 → 65.71 (**+47.2%**) | 187.27 → 123.94 (**+33.8%**) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 55.21 → 50.07 (+9.3%) | 125.32 → 62.18 (**+50.4%**) |
| Video · Auto | 49.40 → 50.38 (-2.0%) | 143.38 → 80.06 (**+44.2%**) |
| Video · OpenGL | 50.74 → 51.91 (-2.3%) | 223.06 → 161.25 (+27.7%) |
| Links · Raster | 52.31 → 53.03 (-1.4%) | 34.12 → 8.61 (**+74.8%**) |
| Links · OpenGL | 48.44 → 49.21 (-1.6%) | 170.27 → 107.40 (**+36.9%**) |
| Copies · Raster | 54.66 → 49.76 (+9.0%) | 34.42 → 10.00 (**+71.0%**) |
| Copies · OpenGL | 52.58 → 51.37 (+2.3%) | 183.21 → 104.82 (**+42.8%**) |
| Resize · Raster | 52.45 → 58.05 (-10.7%) | 93.91 → 32.77 (**+65.1%**) |
| Resize · OpenGL | 53.58 → 51.77 (+3.4%) | 135.21 → 68.49 (**+49.3%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4881.18 → 4852.90 (+0.6%) | 5019.98 → 5018.91 (0.0%) |
| Video · Auto | 2998.46 → 2951.04 (+1.6%) | 5020.31 → 5020.85 (0.0%) |
| Video · OpenGL | 358.97 → 316.17 (+11.9%) | 5032.57 → 5032.29 (0.0%) |
| Links · Raster | 118.32 → 72.33 (**+38.9%**) | 2381.00 → 2380.93 (0.0%) |
| Links · OpenGL | 217.05 → 175.23 (+19.3%) | 2381.71 → 2381.76 (0.0%) |
| Copies · Raster | 111.95 → 79.17 (+29.3%) | 2381.10 → 2380.78 (0.0%) |
| Copies · OpenGL | 218.84 → 180.51 (+17.5%) | 2381.27 → 2381.97 (0.0%) |
| Resize · Raster | 458.93 → 269.47 (**+41.3%**) | 2383.79 → 2382.43 (+0.1%) |
| Resize · OpenGL | 423.34 → 336.38 (+20.5%) | 2390.05 → 2385.76 (+0.2%) |
| 96 JPEG decodes | 332.61 → 333.60 (-0.3%) | 333.50 → 335.80 (-0.7%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.84 → 0.81 (+3.1%) |
| Links · OpenGL | 12.83 → 2.33 (**+81.9%**) |
| Copies · Raster | 0.82 → 0.72 (+13.0%) |
| Copies · OpenGL | 12.92 → 2.47 (**+80.9%**) |
| Resize · Raster | 4.26 → 2.80 (**+34.2%**) |
| Resize · OpenGL | 0.93 → 0.88 (+5.8%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 31.76 → 27.99 (+11.9%) | 225.22 → 186.39 (+17.2%) | 79.23 → 70.06 (+11.6%) |
| Video · Auto | 31.80 → 31.81 (-0.1%) | 246.28 → 187.47 (+23.9%) | 179.03 → 102.78 (**+42.6%**) |
| Video · OpenGL | 31.78 → 31.81 (-0.1%) | 199.24 → 111.49 (**+44.0%**) | 152.28 → 95.01 (**+37.6%**) |
| Links · Raster | 31.22 → 30.33 (+2.9%) | 31.04 → 28.72 (+7.5%) | 34.16 → 28.83 (+15.6%) |
| Links · OpenGL | 31.12 → 30.49 (+2.0%) | 65.68 → 65.16 (+0.8%) | 66.23 → 65.71 (+0.8%) |
| Copies · Raster | 31.27 → 31.23 (+0.1%) | 31.15 → 29.15 (+6.4%) | 34.26 → 32.71 (+4.5%) |
| Copies · OpenGL | 30.35 → 31.14 (-2.6%) | 67.18 → 68.16 (-1.5%) | 67.67 → 68.60 (-1.4%) |
| Resize · Raster | 31.66 → 31.77 (-0.3%) | 34.83 → 35.64 (-2.3%) | 32.52 → 33.46 (-2.9%) |
| Resize · OpenGL | 31.71 → 31.78 (-0.2%) | 66.63 → 70.13 (-5.3%) | 64.82 → 68.26 (-5.3%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 0.00 → 0.00 | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.64 → 16.64 (0.0%) | 17.43 → 17.31 (+0.7%) |
| 10k files · OpenGL | 16.63 → 16.65 (-0.1%) | 17.38 → 17.42 (-0.3%) |
| 10k files · Software | 16.65 → 16.66 (0.0%) | 17.55 → 17.31 (+1.4%) |
| 1M synthetic · Vulkan | 16.65 → 16.65 (0.0%) | 17.39 → 17.28 (+0.6%) |
| 1M synthetic · OpenGL | 16.64 → 16.64 (0.0%) | 17.59 → 17.33 (+1.5%) |
| 1M synthetic · Software | 16.69 → 16.65 (+0.2%) | 17.43 → 17.38 (+0.3%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 11 | 9 | 0 | 0 |
| Desktop memory in MiB | 2 | 10 | 6 | 0 |
| Qt Quick startup in ms | 12 | 0 | 0 | 0 |
| Qt Quick frame submission in ms | 9 | 3 | 0 | 0 |
| Qt Quick memory and idle work | 9 | 5 | 0 | 4 |
| Preview and grid latency in ms | 8 | 5 | 5 | 0 |
| Rendering CPU time and wall time in ms | 2 | 7 | 2 | 9 |
| Grid and resize input to paint in ms | 3 | 3 | 0 | 0 |
| Preview and grid PSS in MiB | 3 | 13 | 11 | 0 |
| Video frame drops | 0 | 0 | 0 | 6 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**59 of 138** variable measurements reached the goal. The 31 checks are separate. Percentages use unrounded medians.

## OpenGL video follow-up

We repeated the five-second clip after seeing intermittent frame drops. Only the new decoder trials count toward the current score. Each cell shows reference → candidate.

| Pairs | Preview ready (ms) | CPU (ms) | Renderer drops by round | Decoder drops by round |
| --- | ---: | ---: | --- | --- |
| Original | 245.07 → 198.07 (+19.2%) | 387.70 → 405.35 (-4.6%) | 2, 0, 0 → 3, 1, 5 | 0, 0, 0 → 0, 0, 0 |
| Repeat | 382.21 → 197.33 (**+48.4%**) | 387.48 → 358.28 (+7.5%) | 1, 0, 0, 4, 0, 0 → 0, 0, 0, 9, 1, 0 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 |
| New decoder settings | 223.06 → 161.25 (+27.7%) | 358.97 → 316.17 (+11.9%) | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 |

## Earlier video timings in ms

| Workload | Listing | Ready | CPU | Elapsed |
| --- | ---: | ---: | ---: | ---: |
| Video · Off | 51.68 → 51.05 (+1.2%) | 124.13 → 64.26 (**+48.2%**) | 4967.67 → 4952.48 (+0.3%) | 5019.85 → 5020.66 (0.0%) |
| Video · Auto | 53.62 → 56.69 (-5.7%) | 142.60 → 79.70 (**+44.1%**) | 3119.66 → 3027.70 (+2.9%) | 5020.05 → 5021.42 (0.0%) |
| Video · OpenGL | 52.64 → 52.63 (0.0%) | 245.07 → 198.07 (+19.2%) | 387.70 → 405.35 (-4.6%) | 5032.63 → 5022.19 (+0.2%) |

## Earlier video PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 31.80 → 31.82 (0.0%) | 229.99 → 230.22 (-0.1%) | 86.29 → 85.62 (+0.8%) |
| Video · Auto | 31.75 → 31.71 (+0.1%) | 255.64 → 247.93 (+3.0%) | 173.34 → 184.70 (-6.6%) |
| Video · OpenGL | 35.62 → 31.80 (+10.7%) | 204.90 → 204.22 (+0.3%) | 151.80 → 149.89 (+1.3%) |

## Earlier video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 0.00 → 3.00 | 0.00 → 0.00 |

## Earlier Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.455 → 0.274 (**+39.9%**) | 0.681 → 0.523 (+23.3%) |
| 10k files · OpenGL | 0.364 → 0.247 (**+32.0%**) | 0.584 → 0.392 (**+32.8%**) |
| 10k files · Software | 1.107 → 0.925 (+16.4%) | 1.625 → 1.473 (+9.4%) |
| 1M synthetic · Vulkan | 0.418 → 0.270 (**+35.4%**) | 0.725 → 0.466 (**+35.7%**) |
| 1M synthetic · OpenGL | 0.355 → 0.244 (**+31.3%**) | 0.573 → 0.449 (+21.5%) |
| 1M synthetic · Software | 1.089 → 0.906 (+16.8%) | 1.560 → 1.413 (+9.4%) |

## Distinct-image control

This additional workload uses 81 different 4K frames. The two original grids use the same image for every thumbnail. This control shows how performance changes when the grid cannot reuse decoded images. It is separate from the original score.

## Distinct images in ms

| Workload | Listing | Ready | CPU | Elapsed | Paint p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Distinct · Raster | 48.84 → 49.33 (-1.0%) | 34.70 → 20.16 (**+41.9%**) | 110.39 → 109.60 (+0.7%) | 2380.61 → 2380.67 (0.0%) | 0.79 → 0.74 (+6.9%) |
| Distinct · OpenGL | 51.70 → 47.67 (+7.8%) | 170.15 → 107.41 (**+36.9%**) | 217.25 → 213.94 (+1.5%) | 2381.69 → 2381.92 (0.0%) | 12.74 → 2.48 (**+80.5%**) |

## Distinct image PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Distinct · Raster | 31.06 → 27.46 (+11.6%) | 31.16 → 30.29 (+2.8%) | 34.16 → 29.01 (+15.1%) |
| Distinct · OpenGL | 31.08 → 31.23 (-0.5%) | 67.14 → 68.82 (-2.5%) | 67.58 → 69.28 (-2.5%) |

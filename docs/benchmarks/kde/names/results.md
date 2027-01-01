# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

All workloads compare `91651ee` with `489b375`. The [desktop timings](samples.csv) use 20 pairs per task. [Memory](memory.csv), [Qt Quick](quick.json) and [media](media.json) use five pairs per workload.

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 65.08 → 61.93 (+4.9%) | 65.13 → 61.96 (+4.9%) | 18/20 | 0/20 |
| Launch, 10,000 files | 75.05 → 63.52 (+15.4%) | 75.09 → 63.55 (+15.4%) | 19/20 | 1/20 |
| Enter large folder | 15.13 → 10.21 (**+32.5%**) | 15.18 → 10.24 (**+32.5%**) | 19/20 | 14/20 |
| Back | 5.65 → 4.62 (+18.3%) | 5.68 → 4.64 (+18.3%) | 16/20 | 5/20 |
| Forward | 14.97 → 10.08 (**+32.7%**) | 15.01 → 10.13 (**+32.5%**) | 20/20 | 15/20 |
| Filter | 4.74 → 3.64 (+23.2%) | 4.78 → 3.68 (+23.0%) | 20/20 | 10/20 |
| Clear filter | 3.51 → 2.45 (**+30.3%**) | 3.54 → 2.48 (+29.9%) | 19/20 | 12/20 |
| Show hidden | 3.70 → 2.69 (+27.4%) | 3.73 → 2.74 (+26.6%) | 19/20 | 5/20 |
| Hide hidden | 3.61 → 2.41 (**+33.4%**) | 3.65 → 2.47 (**+32.2%**) | 20/20 | 11/20 |
| Reverse name sort | 5.82 → 2.72 (**+53.3%**) | 5.85 → 2.75 (**+52.9%**) | 20/20 | 16/20 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 16.95 → 17.06 (-0.6%) | 12.07 → 12.17 (-0.8%) | 50.34 → 50.72 (-0.8%) |
| 100,000 files | 27.54 → 18.10 (**+34.3%**) | 22.63 → 13.20 (**+41.7%**) | 61.01 → 51.91 (+14.9%) |
| After large folder | 17.04 → 17.11 (-0.4%) | 12.13 → 12.20 (-0.5%) | 50.52 → 50.90 (-0.8%) |
| Image grid | 25.84 → 18.26 (+29.3%) | 20.92 → 13.34 (**+36.2%**) | 59.54 → 52.31 (+12.1%) |
| Back to details | 23.10 → 17.91 (+22.5%) | 18.17 → 12.98 (+28.6%) | 57.08 → 51.95 (+9.0%) |
| After images | 23.16 → 17.95 (+22.5%) | 18.22 → 13.03 (+28.5%) | 57.13 → 52.00 (+9.0%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 189.91 → 105.24 (**+44.6%**) | 189.91 → 105.24 (**+44.6%**) |
| 10k files · OpenGL | 183.62 → 121.74 (**+33.7%**) | 183.62 → 121.74 (**+33.7%**) |
| 10k files · Software | 160.56 → 80.78 (**+49.7%**) | 160.56 → 80.78 (**+49.7%**) |
| 1M synthetic · Vulkan | 1193.97 → 188.00 (**+84.3%**) | 1193.97 → 188.00 (**+84.3%**) |
| 1M synthetic · OpenGL | 1158.27 → 208.43 (**+82.0%**) | 1158.27 → 208.43 (**+82.0%**) |
| 1M synthetic · Software | 1125.36 → 175.30 (**+84.4%**) | 1125.36 → 175.30 (**+84.4%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.461 → 0.248 (**+46.1%**) | 0.707 → 0.524 (+25.9%) |
| 10k files · OpenGL | 0.369 → 0.171 (**+53.7%**) | 0.590 → 0.387 (**+34.3%**) |
| 10k files · Software | 1.227 → 0.605 (**+50.7%**) | 1.637 → 0.903 (**+44.8%**) |
| 1M synthetic · Vulkan | 0.463 → 0.260 (**+43.9%**) | 0.731 → 0.533 (+27.1%) |
| 1M synthetic · OpenGL | 0.331 → 0.184 (**+44.4%**) | 0.610 → 0.466 (+23.7%) |
| 1M synthetic · Software | 1.139 → 0.681 (**+40.2%**) | 1.593 → 1.028 (**+35.5%**) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 57.90 → 38.52 (**+33.5%**) | 151.16 → 127.06 (+15.9%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 74.85 → 55.85 (+25.4%) | 183.43 → 159.64 (+13.0%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 59.66 → 40.24 (**+32.5%**) | 124.50 → 100.44 (+19.3%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 120.77 → 48.90 (**+59.5%**) | 214.11 → 137.46 (**+35.8%**) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 137.50 → 67.66 (**+50.8%**) | 246.26 → 171.38 (**+30.4%**) | 0.00 → 0.00 |
| 1M synthetic · Software | 122.61 → 51.49 (**+58.0%**) | 187.46 → 111.53 (**+40.5%**) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 48.00 → 56.20 (-17.1%) | 125.08 → 64.28 (**+48.6%**) |
| Video · Auto | 50.46 → 53.12 (-5.3%) | 140.33 → 79.08 (**+43.6%**) |
| Video · OpenGL | 51.91 → 56.32 (-8.5%) | 467.98 → 343.83 (+26.5%) |
| Links · Raster | 52.17 → 49.89 (+4.4%) | 35.21 → 9.26 (**+73.7%**) |
| Links · OpenGL | 50.47 → 51.92 (-2.9%) | 185.13 → 106.61 (**+42.4%**) |
| Copies · Raster | 55.07 → 49.86 (+9.5%) | 35.47 → 9.14 (**+74.2%**) |
| Copies · OpenGL | 51.55 → 52.83 (-2.5%) | 172.16 → 110.33 (**+35.9%**) |
| Resize · Raster | 53.11 → 52.85 (+0.5%) | 93.98 → 32.05 (**+65.9%**) |
| Resize · OpenGL | 55.08 → 48.80 (+11.4%) | 133.06 → 70.06 (**+47.3%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4881.21 → 4871.26 (+0.2%) | 5019.88 → 5019.05 (0.0%) |
| Video · Auto | 2984.55 → 2971.85 (+0.4%) | 5020.29 → 5020.26 (0.0%) |
| Video · OpenGL | 465.05 → 365.61 (+21.4%) | 5032.33 → 5032.48 (0.0%) |
| Links · Raster | 111.68 → 72.62 (**+35.0%**) | 2380.68 → 2380.68 (0.0%) |
| Links · OpenGL | 214.13 → 172.56 (+19.4%) | 2381.33 → 2381.46 (0.0%) |
| Copies · Raster | 111.31 → 72.23 (**+35.1%**) | 2380.98 → 2380.86 (0.0%) |
| Copies · OpenGL | 221.49 → 174.14 (+21.4%) | 2381.81 → 2381.25 (0.0%) |
| Resize · Raster | 438.43 → 269.81 (**+38.5%**) | 2383.91 → 2381.89 (+0.1%) |
| Resize · OpenGL | 428.47 → 310.91 (+27.4%) | 2387.45 → 2389.94 (-0.1%) |
| 96 JPEG decodes | 334.24 → 330.05 (+1.3%) | 338.02 → 330.84 (+2.1%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.90 → 0.75 (+16.4%) |
| Links · OpenGL | 12.87 → 2.08 (**+83.8%**) |
| Copies · Raster | 0.81 → 0.69 (+14.6%) |
| Copies · OpenGL | 13.17 → 2.31 (**+82.5%**) |
| Resize · Raster | 4.12 → 2.96 (+28.2%) |
| Resize · OpenGL | 0.94 → 0.89 (+5.6%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 25.56 → 29.46 (-15.3%) | 226.16 → 187.18 (+17.2%) | 82.05 → 69.09 (+15.8%) |
| Video · Auto | 29.41 → 29.51 (-0.3%) | 245.94 → 183.50 (+25.4%) | 174.06 → 104.41 (**+40.0%**) |
| Video · OpenGL | 25.61 → 29.58 (-15.5%) | 198.88 → 111.32 (**+44.0%**) | 136.48 → 94.67 (**+30.6%**) |
| Links · Raster | 29.10 → 29.22 (-0.4%) | 29.09 → 26.82 (+7.8%) | 32.94 → 30.64 (+7.0%) |
| Links · OpenGL | 29.16 → 29.19 (-0.1%) | 63.16 → 62.84 (+0.5%) | 63.63 → 63.29 (+0.5%) |
| Copies · Raster | 29.07 → 29.18 (-0.4%) | 29.08 → 26.99 (+7.2%) | 32.99 → 30.53 (+7.4%) |
| Copies · OpenGL | 29.12 → 29.18 (-0.2%) | 63.20 → 64.19 (-1.6%) | 63.65 → 64.68 (-1.6%) |
| Resize · Raster | 29.48 → 29.51 (-0.1%) | 32.61 → 33.27 (-2.0%) | 30.37 → 31.05 (-2.2%) |
| Resize · OpenGL | 29.45 → 25.64 (+13.0%) | 65.89 → 66.06 (-0.3%) | 64.13 → 64.26 (-0.2%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 3.00 → 1.00 (**+66.7%**) | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.64 → 16.62 (+0.1%) | 17.49 → 17.68 (-1.1%) |
| 10k files · OpenGL | 16.65 → 16.67 (-0.1%) | 17.39 → 17.52 (-0.7%) |
| 10k files · Software | 16.70 → 16.65 (+0.3%) | 17.63 → 17.41 (+1.3%) |
| 1M synthetic · Vulkan | 16.64 → 16.68 (-0.2%) | 17.45 → 17.55 (-0.5%) |
| 1M synthetic · OpenGL | 16.64 → 16.65 (0.0%) | 17.41 → 17.57 (-0.9%) |
| 1M synthetic · Software | 16.68 → 16.66 (+0.1%) | 17.53 → 17.38 (+0.8%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 9 | 11 | 0 | 0 |
| Desktop memory in MiB | 3 | 9 | 6 | 0 |
| Qt Quick startup in ms | 12 | 0 | 0 | 0 |
| Qt Quick frame submission in ms | 9 | 3 | 0 | 0 |
| Qt Quick memory and idle work | 10 | 4 | 0 | 4 |
| Preview and grid latency in ms | 8 | 5 | 5 | 0 |
| Rendering CPU time and wall time in ms | 3 | 8 | 0 | 9 |
| Grid and resize input to paint in ms | 2 | 4 | 0 | 0 |
| Preview and grid PSS in MiB | 3 | 10 | 14 | 0 |
| Video frame drops | 1 | 0 | 0 | 5 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**60 of 139** variable measurements reached the goal. The 30 checks are separate. Percentages use unrounded medians.

## Video playback by round

Each cell lists all five rounds for the reference → candidate. A median of zero can hide intermittent dropped frames.

| Mode | Renderer drops | Decoder drops | Paint events |
| --- | --- | --- | --- |
| Video · Off | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 301, 301, 301, 301, 301 → 301, 301, 301, 301, 301 |
| Video · Auto | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 300, 300, 300, 300, 300 → 300, 301, 301, 300, 300 |
| Video · OpenGL | 1, 3, 5, 3, 1 → 6, 2, 0, 1, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 300, 300, 295, 298, 300 → 295, 298, 308, 300, 300 |

## Distinct-image control

This additional workload uses 81 different 4K frames. The two original grids use the same image for every thumbnail. This control shows how performance changes when the grid cannot reuse decoded images. It is separate from the original score.

## Distinct images in ms

| Workload | Listing | Ready | CPU | Elapsed | Paint p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Distinct · Raster | 50.47 → 51.35 (-1.7%) | 35.34 → 20.19 (**+42.9%**) | 111.91 → 102.73 (+8.2%) | 2380.76 → 2380.82 (0.0%) | 0.80 → 0.69 (+12.9%) |
| Distinct · OpenGL | 49.69 → 52.22 (-5.1%) | 178.10 → 119.12 (**+33.1%**) | 215.71 → 208.97 (+3.1%) | 2381.83 → 2381.57 (0.0%) | 12.81 → 2.34 (**+81.8%**) |

## Distinct image PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Distinct · Raster | 29.05 → 29.17 (-0.4%) | 29.09 → 28.26 (+2.8%) | 32.89 → 26.93 (+18.1%) |
| Distinct · OpenGL | 25.36 → 29.19 (-15.1%) | 63.19 → 64.79 (-2.5%) | 63.64 → 65.26 (-2.6%) |

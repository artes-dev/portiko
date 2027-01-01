# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 67.99 → 64.76 (+4.7%) | 68.02 → 64.81 (+4.7%) | 18/24 | 1/24 |
| Launch, 10,000 files | 79.32 → 66.88 (+15.7%) | 79.36 → 66.91 (+15.7%) | 19/24 | 3/24 |
| Enter large folder | 16.92 → 10.40 (**+38.5%**) | 16.94 → 10.43 (**+38.5%**) | 24/24 | 18/24 |
| Back | 5.78 → 4.73 (+18.1%) | 5.82 → 4.78 (+18.0%) | 20/24 | 4/24 |
| Forward | 15.19 → 10.30 (**+32.2%**) | 15.23 → 10.41 (**+31.6%**) | 23/24 | 15/24 |
| Filter | 4.83 → 2.78 (**+42.4%**) | 4.90 → 2.83 (**+42.3%**) | 24/24 | 15/24 |
| Clear filter | 3.57 → 2.42 (**+32.1%**) | 3.61 → 2.49 (**+30.9%**) | 24/24 | 15/24 |
| Show hidden | 3.78 → 2.65 (+29.8%) | 3.81 → 2.70 (+29.2%) | 24/24 | 7/24 |
| Hide hidden | 3.63 → 2.51 (**+31.0%**) | 3.68 → 2.55 (**+30.8%**) | 24/24 | 14/24 |
| Reverse name sort | 5.91 → 3.71 (**+37.1%**) | 5.94 → 3.77 (**+36.6%**) | 23/24 | 21/24 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 18.86 → 18.92 (-0.4%) | 12.97 → 13.06 (-0.7%) | 50.54 → 50.71 (-0.3%) |
| 100,000 files | 29.45 → 27.06 (+8.1%) | 23.56 → 21.18 (+10.1%) | 61.20 → 58.99 (+3.6%) |
| After large folder | 18.95 → 18.99 (-0.2%) | 13.04 → 13.11 (-0.5%) | 50.74 → 50.93 (-0.4%) |
| Image grid | 27.84 → 27.94 (-0.4%) | 21.93 → 21.98 (-0.2%) | 59.92 → 60.16 (-0.4%) |
| Back to details | 24.20 → 23.13 (+4.4%) | 18.24 → 17.16 (+5.9%) | 56.03 → 55.29 (+1.3%) |
| After images | 24.23 → 23.18 (+4.3%) | 18.29 → 17.22 (+5.8%) | 56.09 → 55.33 (+1.3%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 188.66 → 116.18 (**+38.4%**) | 188.66 → 116.18 (**+38.4%**) |
| 10k files · OpenGL | 191.21 → 142.68 (+25.4%) | 191.21 → 142.68 (+25.4%) |
| 10k files · Software | 174.59 → 99.57 (**+43.0%**) | 174.59 → 99.57 (**+43.0%**) |
| 1M synthetic · Vulkan | 1230.06 → 255.23 (**+79.3%**) | 1230.06 → 255.23 (**+79.3%**) |
| 1M synthetic · OpenGL | 1178.78 → 291.77 (**+75.2%**) | 1178.78 → 291.77 (**+75.2%**) |
| 1M synthetic · Software | 1209.98 → 264.44 (**+78.1%**) | 1209.98 → 264.44 (**+78.1%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.525 → 0.396 (+24.6%) | 0.747 → 0.649 (+13.1%) |
| 10k files · OpenGL | 0.369 → 0.275 (+25.4%) | 0.652 → 0.466 (+28.5%) |
| 10k files · Software | 1.138 → 1.349 (-18.6%) | 1.630 → 1.852 (-13.6%) |
| 1M synthetic · Vulkan | 0.501 → 0.358 (+28.6%) | 0.742 → 0.635 (+14.5%) |
| 1M synthetic · OpenGL | 0.348 → 0.281 (+19.1%) | 0.585 → 0.495 (+15.3%) |
| 1M synthetic · Software | 1.186 → 1.283 (-8.2%) | 1.599 → 1.825 (-14.1%) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 73.60 → 54.31 (+26.2%) | 150.59 → 130.96 (+13.0%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 90.67 → 71.85 (+20.8%) | 182.28 → 162.90 (+10.6%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 69.72 → 50.80 (+27.1%) | 124.35 → 105.21 (+15.4%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 136.57 → 97.06 (+28.9%) | 213.63 → 173.89 (+18.6%) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 153.97 → 114.52 (+25.6%) | 245.66 → 205.78 (+16.2%) | 0.00 → 0.00 |
| 1M synthetic · Software | 132.65 → 92.36 (**+30.4%**) | 187.11 → 146.68 (+21.6%) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 50.57 → 54.98 (-8.7%) | 122.97 → 60.87 (**+50.5%**) |
| Video · Auto | 49.17 → 53.34 (-8.5%) | 144.85 → 81.98 (**+43.4%**) |
| Video · OpenGL | 55.37 → 51.25 (+7.4%) | 206.19 → 162.04 (+21.4%) |
| Links · Raster | 53.70 → 50.88 (+5.3%) | 33.90 → 9.31 (**+72.5%**) |
| Links · OpenGL | 56.37 → 49.52 (+12.2%) | 182.16 → 115.32 (**+36.7%**) |
| Copies · Raster | 51.25 → 54.30 (-6.0%) | 33.97 → 21.00 (**+38.2%**) |
| Copies · OpenGL | 52.59 → 51.35 (+2.4%) | 176.66 → 103.94 (**+41.2%**) |
| Resize · Raster | 53.21 → 57.77 (-8.6%) | 92.98 → 32.76 (**+64.8%**) |
| Resize · OpenGL | 52.14 → 52.84 (-1.3%) | 132.74 → 67.80 (**+48.9%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4942.13 → 4957.89 (-0.3%) | 5020.10 → 5020.87 (0.0%) |
| Video · Auto | 3091.38 → 3050.00 (+1.3%) | 5020.00 → 5020.52 (0.0%) |
| Video · OpenGL | 425.53 → 347.22 (+18.4%) | 5033.30 → 5032.17 (0.0%) |
| Links · Raster | 120.35 → 78.06 (**+35.1%**) | 2380.88 → 2380.62 (0.0%) |
| Links · OpenGL | 241.99 → 203.28 (+16.0%) | 2382.21 → 2382.38 (0.0%) |
| Copies · Raster | 123.28 → 116.03 (+5.9%) | 2380.74 → 2381.07 (0.0%) |
| Copies · OpenGL | 232.27 → 214.76 (+7.5%) | 2381.97 → 2381.82 (0.0%) |
| Resize · Raster | 459.34 → 294.07 (**+36.0%**) | 2383.78 → 2382.90 (0.0%) |
| Resize · OpenGL | 454.08 → 365.91 (+19.4%) | 2392.61 → 2389.14 (+0.1%) |
| 96 JPEG decodes | 329.95 → 337.55 (-2.3%) | 332.10 → 338.66 (-2.0%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.94 → 0.70 (+25.8%) |
| Links · OpenGL | 12.24 → 2.34 (**+80.8%**) |
| Copies · Raster | 0.89 → 0.78 (+12.3%) |
| Copies · OpenGL | 12.25 → 2.44 (**+80.1%**) |
| Resize · Raster | 4.41 → 2.84 (**+35.7%**) |
| Resize · OpenGL | 0.94 → 1.02 (-9.2%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 32.75 → 32.68 (+0.2%) | 234.10 → 234.20 (0.0%) | 97.77 → 86.21 (+11.8%) |
| Video · Auto | 28.87 → 32.70 (-13.3%) | 257.37 → 256.85 (+0.2%) | 190.70 → 190.51 (+0.1%) |
| Video · OpenGL | 32.72 → 28.87 (+11.7%) | 212.16 → 211.87 (+0.1%) | 152.64 → 158.67 (-4.0%) |
| Links · Raster | 32.27 → 32.36 (-0.3%) | 32.52 → 32.07 (+1.4%) | 32.62 → 35.99 (-10.3%) |
| Links · OpenGL | 32.30 → 32.29 (0.0%) | 71.92 → 71.52 (+0.5%) | 72.45 → 72.07 (+0.5%) |
| Copies · Raster | 32.23 → 28.30 (+12.2%) | 32.44 → 34.01 (-4.8%) | 32.44 → 37.88 (-16.8%) |
| Copies · OpenGL | 32.34 → 32.32 (+0.1%) | 70.38 → 71.88 (-2.1%) | 71.03 → 72.40 (-1.9%) |
| Resize · Raster | 31.04 → 35.17 (-13.3%) | 36.05 → 36.77 (-2.0%) | 37.71 → 38.42 (-1.9%) |
| Resize · OpenGL | 32.71 → 32.70 (+0.1%) | 74.89 → 74.79 (+0.1%) | 73.18 → 73.08 (+0.1%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 0.00 → 0.00 | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.66 → 16.65 (+0.1%) | 17.40 → 17.29 (+0.7%) |
| 10k files · OpenGL | 16.63 → 16.65 (-0.2%) | 17.55 → 17.42 (+0.7%) |
| 10k files · Software | 16.69 → 16.67 (+0.1%) | 17.40 → 17.52 (-0.7%) |
| 1M synthetic · Vulkan | 16.64 → 16.66 (-0.1%) | 17.49 → 17.22 (+1.6%) |
| 1M synthetic · OpenGL | 16.68 → 16.64 (+0.2%) | 17.49 → 17.41 (+0.5%) |
| 1M synthetic · Software | 16.67 → 16.70 (-0.1%) | 17.47 → 17.41 (+0.4%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 12 | 8 | 0 | 0 |
| Desktop memory in MiB | 0 | 9 | 9 | 0 |
| Qt Quick startup in ms | 10 | 2 | 0 | 0 |
| Qt Quick frame submission in ms | 0 | 8 | 4 | 0 |
| Qt Quick memory and idle work | 3 | 11 | 0 | 4 |
| Preview and grid latency in ms | 8 | 5 | 5 | 0 |
| Rendering CPU time and wall time in ms | 2 | 6 | 3 | 9 |
| Grid and resize input to paint in ms | 3 | 2 | 1 | 0 |
| Preview and grid PSS in MiB | 0 | 15 | 12 | 0 |
| Video frame drops | 0 | 0 | 0 | 6 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**38 of 138** variable measurements reached the goal. The 31 checks are separate. Percentages use unrounded medians.

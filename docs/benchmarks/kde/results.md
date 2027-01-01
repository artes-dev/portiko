# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 145.20 → 138.78 (+4.4%) | 145.29 → 138.88 (+4.4%) | 9/12 | 0/12 |
| Launch, 10,000 files | 180.15 → 145.24 (+19.4%) | 180.23 → 145.33 (+19.4%) | 10/12 | 3/12 |
| Enter large folder | 35.35 → 18.62 (**+47.3%**) | 35.43 → 18.71 (**+47.2%**) | 11/12 | 9/12 |
| Back | 9.88 → 8.20 (+17.0%) | 9.95 → 8.26 (+16.9%) | 10/12 | 2/12 |
| Forward | 36.14 → 18.07 (**+50.0%**) | 36.22 → 18.13 (**+49.9%**) | 12/12 | 10/12 |
| Filter | 8.63 → 6.64 (+23.1%) | 8.71 → 6.72 (+22.8%) | 9/12 | 3/12 |
| Clear filter | 6.61 → 4.04 (**+38.9%**) | 6.71 → 4.16 (**+38.0%**) | 10/12 | 9/12 |
| Show hidden | 6.67 → 5.10 (+23.6%) | 6.81 → 5.17 (+24.1%) | 10/12 | 5/12 |
| Hide hidden | 7.04 → 3.87 (**+45.1%**) | 7.15 → 3.94 (**+44.8%**) | 11/12 | 9/12 |
| Reverse name sort | 12.57 → 6.90 (**+45.1%**) | 12.65 → 6.98 (**+44.9%**) | 11/12 | 8/12 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 18.86 → 18.92 (-0.3%) | 13.08 → 13.09 (-0.1%) | 50.48 → 50.69 (-0.4%) |
| 100,000 files | 28.94 → 27.07 (+6.5%) | 23.05 → 21.22 (+7.9%) | 60.71 → 58.81 (+3.1%) |
| After large folder | 18.94 → 19.01 (-0.4%) | 13.12 → 13.16 (-0.3%) | 50.67 → 50.93 (-0.5%) |
| Image grid | 27.66 → 27.40 (+0.9%) | 21.79 → 21.57 (+1.0%) | 59.34 → 59.39 (-0.1%) |
| Back to details | 25.09 → 23.84 (+5.0%) | 19.18 → 18.02 (+6.1%) | 56.93 → 55.61 (+2.3%) |
| After images | 25.13 → 23.85 (+5.1%) | 19.23 → 18.05 (+6.1%) | 56.98 → 55.65 (+2.3%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 723.52 → 653.39 (+9.7%) | 723.52 → 653.39 (+9.7%) |
| 10k files · OpenGL | 1844.13 → 1199.45 (**+35.0%**) | 1844.13 → 1199.45 (**+35.0%**) |
| 10k files · Software | 429.88 → 226.75 (**+47.3%**) | 429.88 → 226.75 (**+47.3%**) |
| 1M synthetic · Vulkan | 3099.37 → 717.17 (**+76.9%**) | 3099.37 → 717.17 (**+76.9%**) |
| 1M synthetic · OpenGL | 3561.35 → 1687.18 (**+52.6%**) | 3561.35 → 1687.18 (**+52.6%**) |
| 1M synthetic · Software | 3094.97 → 686.40 (**+77.8%**) | 3094.97 → 686.40 (**+77.8%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.702 → 0.619 (+11.8%) | 1.499 → 1.365 (+8.9%) |
| 10k files · OpenGL | 0.461 → 0.372 (+19.1%) | 1.184 → 1.004 (+15.2%) |
| 10k files · Software | 1.960 → 1.793 (+8.5%) | 3.292 → 2.994 (+9.0%) |
| 1M synthetic · Vulkan | 0.766 → 0.522 (**+31.9%**) | 1.690 → 1.339 (+20.8%) |
| 1M synthetic · OpenGL | 0.484 → 0.415 (+14.3%) | 1.245 → 1.056 (+15.2%) |
| 1M synthetic · Software | 1.949 → 1.759 (+9.7%) | 3.135 → 2.702 (+13.8%) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 71.91 → 52.79 (+26.6%) | 150.82 → 131.46 (+12.8%) | 9.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 85.86 → 69.16 (+19.4%) | 182.71 → 165.64 (+9.3%) | 16.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 69.09 → 50.31 (+27.2%) | 124.64 → 105.48 (+15.4%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 134.86 → 95.16 (+29.4%) | 213.74 → 173.72 (+18.7%) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 149.38 → 109.77 (+26.5%) | 246.04 → 206.13 (+16.2%) | 0.00 → 0.00 |
| 1M synthetic · Software | 131.90 → 91.71 (**+30.5%**) | 187.31 → 146.87 (+21.6%) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 133.64 → 115.53 (+13.6%) | 188.89 → 191.15 (-1.2%) |
| Video · Auto | 126.83 → 117.00 (+7.8%) | 327.84 → 217.03 (**+33.8%**) |
| Video · OpenGL | 114.12 → 119.22 (-4.5%) | 696.58 → 717.92 (-3.1%) |
| Links · Raster | 162.63 → 118.63 (+27.1%) | 95.33 → 19.61 (**+79.4%**) |
| Links · OpenGL | 121.19 → 114.29 (+5.7%) | 421.25 → 310.10 (+26.4%) |
| Copies · Raster | 115.21 → 114.35 (+0.7%) | 97.19 → 52.63 (**+45.8%**) |
| Copies · OpenGL | 190.63 → 116.44 (**+38.9%**) | 1368.07 → 571.99 (**+58.2%**) |
| Resize · Raster | 132.26 → 137.77 (-4.2%) | 111.49 → 53.88 (**+51.7%**) |
| Resize · OpenGL | 116.55 → 129.79 (-11.4%) | 323.33 → 144.89 (**+55.2%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 11143.27 → 11051.82 (+0.8%) | 5022.69 → 5022.32 (0.0%) |
| Video · Auto | 6233.93 → 6908.50 (-10.8%) | 6022.59 → 5768.90 (+4.2%) |
| Video · OpenGL | 2042.32 → 915.80 (**+55.2%**) | 5521.26 → 5180.56 (+6.2%) |
| Links · Raster | 256.33 → 141.38 (**+44.8%**) | 2381.48 → 2381.52 (0.0%) |
| Links · OpenGL | 451.73 → 310.35 (**+31.3%**) | 2492.07 → 2416.51 (+3.0%) |
| Copies · Raster | 267.05 → 249.20 (+6.7%) | 2381.24 → 2381.61 (0.0%) |
| Copies · OpenGL | 495.99 → 405.93 (+18.2%) | 2383.35 → 2535.28 (-6.4%) |
| Resize · Raster | 1085.48 → 634.11 (**+41.6%**) | 2385.81 → 2385.34 (0.0%) |
| Resize · OpenGL | 856.38 → 788.89 (+7.9%) | 2394.47 → 2392.03 (+0.1%) |
| 96 JPEG decodes | 1029.96 → 1005.45 (+2.4%) | 1034.88 → 1011.06 (+2.3%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 2.54 → 2.50 (+1.8%) |
| Links · OpenGL | 37.65 → 35.78 (+5.0%) |
| Copies · Raster | 2.79 → 2.92 (-4.5%) |
| Copies · OpenGL | 33.10 → 46.79 (-41.4%) |
| Resize · Raster | 7.86 → 5.41 (**+31.3%**) |
| Resize · OpenGL | 1.83 → 2.08 (-13.3%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 36.15 → 40.08 (-10.9%) | 233.59 → 241.43 (-3.4%) | 85.64 → 93.54 (-9.2%) |
| Video · Auto | 39.94 → 40.11 (-0.4%) | 273.86 → 273.74 (0.0%) | 177.75 → 174.76 (+1.7%) |
| Video · OpenGL | 36.16 → 36.29 (-0.4%) | 203.60 → 204.13 (-0.3%) | 154.63 → 152.97 (+1.1%) |
| Links · Raster | 35.73 → 39.79 (-11.3%) | 32.01 → 31.80 (+0.6%) | 32.01 → 31.81 (+0.6%) |
| Links · OpenGL | 39.75 → 39.63 (+0.3%) | 67.33 → 67.04 (+0.4%) | 67.94 → 67.58 (+0.5%) |
| Copies · Raster | 35.73 → 39.73 (-11.2%) | 43.82 → 33.63 (+23.2%) | 43.77 → 33.64 (+23.1%) |
| Copies · OpenGL | 31.91 → 35.77 (-12.1%) | 67.22 → 68.77 (-2.3%) | 70.23 → 71.65 (-2.0%) |
| Resize · Raster | 36.25 → 36.26 (0.0%) | 39.51 → 44.13 (-11.7%) | 37.26 → 41.88 (-12.4%) |
| Resize · OpenGL | 40.07 → 36.21 (+9.6%) | 66.42 → 66.53 (-0.2%) | 64.78 → 64.93 (-0.2%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 33.00 → 28.00 (+15.2%) | 0.00 → 0.00 |
| Video · Auto | 12.00 → 13.00 (-8.3%) | 0.00 → 0.00 |
| Video · OpenGL | 53.00 → 51.00 (+3.8%) | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.65 → 16.63 (+0.1%) | 36.21 → 36.58 (-1.0%) |
| 10k files · OpenGL | 16.65 → 16.64 (+0.1%) | 34.82 → 36.91 (-6.0%) |
| 10k files · Software | 16.59 → 16.64 (-0.3%) | 33.31 → 30.03 (+9.9%) |
| 1M synthetic · Vulkan | 16.63 → 16.64 (-0.1%) | 18.51 → 31.38 (-69.5%) |
| 1M synthetic · OpenGL | 16.61 → 16.67 (-0.3%) | 32.71 → 34.69 (-6.1%) |
| 1M synthetic · Software | 16.63 → 16.61 (+0.1%) | 32.27 → 32.74 (-1.4%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 10 | 10 | 0 | 0 |
| Desktop memory in MiB | 0 | 11 | 7 | 0 |
| Qt Quick startup in ms | 10 | 2 | 0 | 0 |
| Qt Quick frame submission in ms | 1 | 11 | 0 | 0 |
| Qt Quick memory and idle work | 3 | 11 | 0 | 4 |
| Preview and grid latency in ms | 7 | 6 | 5 | 0 |
| Rendering CPU time and wall time in ms | 4 | 6 | 1 | 9 |
| Grid and resize input to paint in ms | 1 | 2 | 3 | 0 |
| Preview and grid PSS in MiB | 0 | 11 | 16 | 0 |
| Video frame drops | 0 | 2 | 1 | 3 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**36 of 141** variable measurements reached the goal. The 28 checks are separate. Percentages use unrounded medians.

### Correctness warnings

- 10k files · Vulkan intervalP95Ms fell outside the single-refresh range on the 60 Hz display
- 10k files · OpenGL intervalP95Ms fell outside the single-refresh range on the 60 Hz display
- 10k files · Software intervalP95Ms fell outside the single-refresh range on the 60 Hz display
- 1M synthetic · Vulkan intervalP95Ms fell outside the single-refresh range on the 60 Hz display
- 1M synthetic · OpenGL intervalP95Ms fell outside the single-refresh range on the 60 Hz display
- 1M synthetic · Software intervalP95Ms fell outside the single-refresh range on the 60 Hz display

## Follow-up on variable frame times

The initial results above include two large p95 slowdowns. We repeated each test six times per build, with each build going first three times. These samples stay separate from the original study. Wins count pairs where the candidate took less time.

| 95th percentile in ms | Original | Repeat | Repeat wins |
| --- | ---: | ---: | ---: |
| OpenGL grid paint | 33.10 → 46.79 (-41.4%) | 34.86 → 36.39 (-4.4%) | 3/6 |
| Vulkan frame interval | 18.51 → 31.38 (-69.5%) | 35.84 → 35.20 (+1.8%) | 3/6 |

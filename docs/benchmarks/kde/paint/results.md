# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

Both OpenGL grid workloads use six fresh pairs at `62b22ab` after a change to thumbnail memory management. All other results are from `401f293`. The earlier OpenGL grid measurements appear at the end for comparison.

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 67.66 → 63.53 (+6.1%) | 67.73 → 63.56 (+6.2%) | 17/20 | 0/20 |
| Launch, 10,000 files | 77.21 → 66.26 (+14.2%) | 77.24 → 66.29 (+14.2%) | 17/20 | 0/20 |
| Enter large folder | 16.29 → 10.26 (**+37.0%**) | 16.32 → 10.29 (**+36.9%**) | 19/20 | 14/20 |
| Back | 5.61 → 4.66 (+17.0%) | 5.64 → 4.70 (+16.8%) | 19/20 | 4/20 |
| Forward | 15.76 → 9.39 (**+40.4%**) | 15.79 → 9.45 (**+40.2%**) | 20/20 | 16/20 |
| Filter | 4.69 → 2.74 (**+41.7%**) | 4.72 → 2.80 (**+40.7%**) | 20/20 | 14/20 |
| Clear filter | 3.43 → 2.38 (**+30.6%**) | 3.46 → 2.43 (+29.96%) | 20/20 | 12/20 |
| Show hidden | 3.60 → 2.63 (+26.8%) | 3.63 → 2.67 (+26.5%) | 19/20 | 7/20 |
| Hide hidden | 3.60 → 2.45 (**+31.9%**) | 3.65 → 2.50 (**+31.3%**) | 19/20 | 12/20 |
| Reverse name sort | 5.86 → 3.63 (**+38.0%**) | 5.88 → 3.67 (**+37.7%**) | 20/20 | 16/20 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 18.44 → 18.52 (-0.5%) | 12.78 → 12.88 (-0.8%) | 50.29 → 50.53 (-0.5%) |
| 100,000 files | 28.51 → 23.61 (+17.2%) | 22.83 → 17.96 (+21.3%) | 60.62 → 55.94 (+7.7%) |
| After large folder | 18.57 → 18.65 (-0.4%) | 12.90 → 12.99 (-0.7%) | 50.48 → 50.75 (-0.5%) |
| Image grid | 27.72 → 25.73 (+7.2%) | 22.04 → 20.04 (+9.1%) | 59.82 → 58.03 (+3.0%) |
| Back to details | 25.10 → 19.57 (+22.1%) | 19.43 → 13.89 (+28.5%) | 57.25 → 51.89 (+9.4%) |
| After images | 25.16 → 19.62 (+22.0%) | 19.48 → 13.95 (+28.4%) | 57.31 → 51.94 (+9.4%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 191.54 → 111.39 (**+41.8%**) | 191.54 → 111.39 (**+41.8%**) |
| 10k files · OpenGL | 181.12 → 124.50 (**+31.3%**) | 181.12 → 124.50 (**+31.3%**) |
| 10k files · Software | 166.20 → 88.82 (**+46.6%**) | 166.20 → 88.82 (**+46.6%**) |
| 1M synthetic · Vulkan | 1098.70 → 236.98 (**+78.4%**) | 1098.70 → 236.98 (**+78.4%**) |
| 1M synthetic · OpenGL | 1098.77 → 266.53 (**+75.7%**) | 1098.77 → 266.53 (**+75.7%**) |
| 1M synthetic · Software | 1113.07 → 209.18 (**+81.2%**) | 1113.07 → 209.18 (**+81.2%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.248 → 0.237 (+4.1%) | 0.589 → 0.512 (+13.0%) |
| 10k files · OpenGL | 0.233 → 0.222 (+4.9%) | 0.488 → 0.391 (+19.8%) |
| 10k files · Software | 1.087 → 0.986 (+9.3%) | 1.568 → 1.440 (+8.2%) |
| 1M synthetic · Vulkan | 0.312 → 0.288 (+7.8%) | 0.607 → 0.541 (+11.0%) |
| 1M synthetic · OpenGL | 0.230 → 0.230 (0.0%) | 0.488 → 0.490 (-0.4%) |
| 1M synthetic · Software | 1.052 → 0.874 (+16.9%) | 1.517 → 1.405 (+7.4%) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 66.18 → 48.17 (+27.2%) | 150.79 → 131.09 (+13.1%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 80.77 → 63.92 (+20.9%) | 181.79 → 163.34 (+10.2%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 64.09 → 46.32 (+27.7%) | 124.44 → 105.15 (+15.5%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 129.36 → 79.66 (**+38.4%**) | 213.84 → 162.70 (+23.9%) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 144.67 → 95.59 (**+33.9%**) | 245.61 → 195.39 (+20.4%) | 0.00 → 0.00 |
| 1M synthetic · Software | 126.94 → 76.63 (**+39.6%**) | 187.22 → 135.52 (+27.6%) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 51.41 → 49.79 (+3.1%) | 129.23 → 61.40 (**+52.5%**) |
| Video · Auto | 54.54 → 53.94 (+1.1%) | 150.23 → 83.34 (**+44.5%**) |
| Video · OpenGL | 57.84 → 47.69 (+17.6%) | 469.88 → 274.47 (**+41.6%**) |
| Links · Raster | 51.21 → 47.00 (+8.2%) | 33.40 → 8.87 (**+73.4%**) |
| Links · OpenGL | 49.91 → 49.00 (+1.8%) | 179.80 → 108.16 (**+39.8%**) |
| Copies · Raster | 49.84 → 49.00 (+1.7%) | 33.79 → 19.97 (**+40.9%**) |
| Copies · OpenGL | 47.70 → 48.94 (-2.6%) | 173.79 → 107.25 (**+38.3%**) |
| Resize · Raster | 52.15 → 51.01 (+2.2%) | 94.39 → 32.86 (**+65.2%**) |
| Resize · OpenGL | 51.16 → 47.83 (+6.5%) | 134.10 → 68.17 (**+49.2%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4809.43 → 4792.82 (+0.3%) | 5019.78 → 5020.68 (0.0%) |
| Video · Auto | 2901.97 → 2870.57 (+1.1%) | 5020.10 → 5020.54 (0.0%) |
| Video · OpenGL | 407.41 → 455.49 (-11.8%) | 5032.72 → 5033.09 (0.0%) |
| Links · Raster | 97.60 → 56.51 (**+42.1%**) | 2380.73 → 2380.87 (0.0%) |
| Links · OpenGL | 193.28 → 147.30 (+23.8%) | 2381.47 → 2381.57 (0.0%) |
| Copies · Raster | 101.97 → 91.83 (+9.9%) | 2380.69 → 2380.75 (0.0%) |
| Copies · OpenGL | 184.09 → 182.76 (+0.7%) | 2381.42 → 2381.35 (0.0%) |
| Resize · Raster | 407.32 → 253.44 (**+37.8%**) | 2383.17 → 2381.94 (+0.1%) |
| Resize · OpenGL | 386.75 → 276.81 (+28.4%) | 2382.47 → 2385.80 (-0.1%) |
| 96 JPEG decodes | 338.68 → 328.53 (+3.0%) | 339.74 → 331.47 (+2.4%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.73 → 0.60 (+17.8%) |
| Links · OpenGL | 12.95 → 2.11 (**+83.7%**) |
| Copies · Raster | 0.69 → 0.62 (+10.2%) |
| Copies · OpenGL | 13.21 → 2.01 (**+84.8%**) |
| Resize · Raster | 3.85 → 2.53 (**+34.2%**) |
| Resize · OpenGL | 0.83 → 0.84 (-1.1%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 31.97 → 28.12 (+12.0%) | 232.86 → 232.92 (0.0%) | 92.77 → 88.92 (+4.2%) |
| Video · Auto | 31.93 → 32.03 (-0.3%) | 255.22 → 254.88 (+0.1%) | 184.23 → 184.48 (-0.1%) |
| Video · OpenGL | 31.94 → 32.01 (-0.2%) | 208.24 → 208.22 (0.0%) | 152.50 → 157.65 (-3.4%) |
| Links · Raster | 31.64 → 31.67 (-0.1%) | 31.65 → 29.32 (+7.4%) | 31.70 → 33.16 (-4.6%) |
| Links · OpenGL | 31.57 → 31.68 (-0.3%) | 68.46 → 68.11 (+0.5%) | 68.91 → 68.56 (+0.5%) |
| Copies · Raster | 31.62 → 31.77 (-0.5%) | 31.61 → 30.87 (+2.4%) | 35.53 → 30.97 (+12.8%) |
| Copies · OpenGL | 31.52 → 27.88 (+11.5%) | 68.46 → 70.04 (-2.3%) | 68.92 → 70.50 (-2.3%) |
| Resize · Raster | 31.96 → 32.07 (-0.3%) | 35.17 → 35.99 (-2.3%) | 32.92 → 33.73 (-2.5%) |
| Resize · OpenGL | 32.05 → 28.25 (+11.9%) | 71.39 → 71.36 (+0.1%) | 69.59 → 69.55 (+0.1%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 1.00 → 3.00 (-200.0%) | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.65 → 16.65 (0.0%) | 17.38 → 17.33 (+0.3%) |
| 10k files · OpenGL | 16.65 → 16.65 (0.0%) | 17.40 → 17.25 (+0.9%) |
| 10k files · Software | 16.63 → 16.65 (-0.1%) | 17.57 → 17.45 (+0.7%) |
| 1M synthetic · Vulkan | 16.64 → 16.66 (-0.1%) | 17.42 → 17.10 (+1.8%) |
| 1M synthetic · OpenGL | 16.65 → 16.64 (+0.1%) | 17.37 → 17.27 (+0.5%) |
| 1M synthetic · Software | 16.68 → 16.68 (0.0%) | 17.47 → 17.48 (-0.1%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 11 | 9 | 0 | 0 |
| Desktop memory in MiB | 0 | 12 | 6 | 0 |
| Qt Quick startup in ms | 12 | 0 | 0 | 0 |
| Qt Quick frame submission in ms | 0 | 10 | 2 | 0 |
| Qt Quick memory and idle work | 5 | 9 | 0 | 4 |
| Preview and grid latency in ms | 9 | 8 | 1 | 0 |
| Rendering CPU time and wall time in ms | 2 | 8 | 1 | 9 |
| Grid and resize input to paint in ms | 3 | 2 | 1 | 0 |
| Preview and grid PSS in MiB | 0 | 13 | 14 | 0 |
| Video frame drops | 0 | 0 | 1 | 5 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**42 of 139** variable measurements reached the goal. The 30 checks are separate. Percentages use unrounded medians.

## OpenGL video follow-up

We repeated the five-second clip after seeing intermittent frame drops. These six additional pairs are separate from the three scored pairs. Each cell shows reference → candidate.

| Pairs | Preview ready (ms) | CPU (ms) | Renderer drops by round | Decoder drops by round |
| --- | ---: | ---: | --- | --- |
| Scored | 469.88 → 274.47 (**+41.6%**) | 407.41 → 455.49 (-11.8%) | 1, 1, 5 → 0, 4, 3 | 0, 0, 0 → 0, 0, 0 |
| Repeat | 220.73 → 153.76 (**+30.3%**) | 341.63 → 295.55 (+13.5%) | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 12 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 |

## Earlier OpenGL grid trials

| Workload | Listing (ms) | Ready (ms) | CPU (ms) | Elapsed (ms) | Paint p95 (ms) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Links · OpenGL | 48.51 → 52.63 (-8.5%) | 173.94 → 106.09 (**+39.0%**) | 173.18 → 222.75 (-28.6%) | 2381.40 → 2381.86 (0.0%) | 13.36 → 2.60 (**+80.5%**) |
| Copies · OpenGL | 52.03 → 48.97 (+5.9%) | 183.43 → 107.85 (**+41.2%**) | 210.17 → 232.85 (-10.8%) | 2381.66 → 2381.80 (0.0%) | 12.94 → 2.41 (**+81.4%**) |

## Earlier OpenGL grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Links · OpenGL | 31.63 → 27.90 (+11.8%) | 68.47 → 64.87 (+5.2%) | 68.91 → 65.66 (+4.7%) |
| Copies · OpenGL | 31.54 → 31.77 (-0.7%) | 68.58 → 66.46 (+3.1%) | 69.02 → 67.15 (+2.7%) |

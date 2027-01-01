# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 64.62 → 60.77 (+6.0%) | 64.65 → 60.80 (+6.0%) | 8/12 | 0/12 |
| Launch, 10,000 files | 82.23 → 67.86 (+17.5%) | 82.26 → 67.92 (+17.4%) | 12/12 | 1/12 |
| Enter large folder | 15.51 → 9.60 (**+38.1%**) | 15.54 → 9.64 (**+38.0%**) | 12/12 | 8/12 |
| Back | 5.88 → 4.67 (+20.6%) | 5.93 → 4.71 (+20.7%) | 11/12 | 3/12 |
| Forward | 14.75 → 9.16 (**+37.9%**) | 14.78 → 9.19 (**+37.8%**) | 11/12 | 9/12 |
| Filter | 4.83 → 2.78 (**+42.5%**) | 4.88 → 2.84 (**+41.9%**) | 12/12 | 9/12 |
| Clear filter | 3.50 → 2.47 (+29.4%) | 3.54 → 2.51 (+29.2%) | 12/12 | 7/12 |
| Show hidden | 3.73 → 2.66 (+28.7%) | 3.76 → 2.69 (+28.5%) | 11/12 | 5/12 |
| Hide hidden | 3.49 → 2.44 (**+30.1%**) | 3.52 → 2.49 (+29.3%) | 12/12 | 5/12 |
| Reverse name sort | 5.82 → 3.46 (**+40.5%**) | 5.85 → 3.49 (**+40.3%**) | 12/12 | 10/12 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 18.35 → 18.37 (-0.1%) | 12.83 → 12.87 (-0.3%) | 50.27 → 50.44 (-0.3%) |
| 100,000 files | 28.90 → 23.44 (+18.9%) | 23.36 → 17.89 (+23.4%) | 60.46 → 55.63 (+8.0%) |
| After large folder | 18.44 → 18.43 (0.0%) | 12.89 → 12.90 (0.0%) | 50.46 → 50.66 (-0.4%) |
| Image grid | 27.29 → 27.29 (0.0%) | 21.68 → 21.69 (-0.1%) | 59.50 → 59.76 (-0.4%) |
| Back to details | 24.78 → 22.73 (+8.3%) | 18.90 → 17.11 (+9.4%) | 55.89 → 55.18 (+1.3%) |
| After images | 24.82 → 22.78 (+8.2%) | 18.94 → 17.17 (+9.4%) | 55.94 → 55.24 (+1.2%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 185.30 → 111.33 (**+39.9%**) | 185.30 → 111.33 (**+39.9%**) |
| 10k files · OpenGL | 183.17 → 123.22 (**+32.7%**) | 183.17 → 123.22 (**+32.7%**) |
| 10k files · Software | 167.45 → 92.04 (**+45.0%**) | 167.45 → 92.04 (**+45.0%**) |
| 1M synthetic · Vulkan | 1153.44 → 237.68 (**+79.4%**) | 1153.44 → 237.68 (**+79.4%**) |
| 1M synthetic · OpenGL | 1218.61 → 253.47 (**+79.2%**) | 1218.61 → 253.47 (**+79.2%**) |
| 1M synthetic · Software | 1193.04 → 223.94 (**+81.2%**) | 1193.04 → 223.94 (**+81.2%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.443 → 0.383 (+13.5%) | 0.720 → 0.642 (+10.9%) |
| 10k files · OpenGL | 0.327 → 0.262 (+20.0%) | 0.592 → 0.463 (+21.8%) |
| 10k files · Software | 1.114 → 0.977 (+12.3%) | 1.628 → 1.486 (+8.7%) |
| 1M synthetic · Vulkan | 0.441 → 0.359 (+18.8%) | 0.737 → 0.589 (+20.1%) |
| 1M synthetic · OpenGL | 0.365 → 0.250 (**+31.4%**) | 0.581 → 0.447 (+23.1%) |
| 1M synthetic · Software | 1.122 → 1.020 (+9.1%) | 1.595 → 1.532 (+4.0%) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 71.72 → 52.25 (+27.1%) | 150.66 → 131.11 (+13.0%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 88.85 → 69.95 (+21.3%) | 182.58 → 163.34 (+10.5%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 68.19 → 49.09 (+28.0%) | 124.44 → 105.09 (+15.6%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 134.65 → 83.47 (**+38.0%**) | 213.71 → 162.94 (+23.8%) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 151.61 → 101.02 (**+33.4%**) | 245.86 → 194.98 (+20.7%) | 0.00 → 0.00 |
| 1M synthetic · Software | 130.77 → 79.32 (**+39.3%**) | 187.29 → 135.50 (+27.6%) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 53.41 → 55.02 (-3.0%) | 127.97 → 67.81 (**+47.0%**) |
| Video · Auto | 50.27 → 53.25 (-5.9%) | 148.02 → 86.72 (**+41.4%**) |
| Video · OpenGL | 59.13 → 52.99 (+10.4%) | 247.11 → 206.56 (+16.4%) |
| Links · Raster | 54.15 → 48.74 (+10.0%) | 34.19 → 8.15 (**+76.2%**) |
| Links · OpenGL | 59.52 → 51.72 (+13.1%) | 182.69 → 129.11 (+29.3%) |
| Copies · Raster | 54.27 → 50.87 (+6.3%) | 34.47 → 19.66 (**+43.0%**) |
| Copies · OpenGL | 52.95 → 52.44 (+1.0%) | 175.53 → 119.42 (**+32.0%**) |
| Resize · Raster | 56.09 → 55.91 (+0.3%) | 91.11 → 33.50 (**+63.2%**) |
| Resize · OpenGL | 54.51 → 55.00 (-0.9%) | 137.26 → 70.93 (**+48.3%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4984.38 → 4988.07 (-0.1%) | 5019.71 → 5020.63 (0.0%) |
| Video · Auto | 3124.05 → 3006.23 (+3.8%) | 5021.61 → 5021.36 (0.0%) |
| Video · OpenGL | 392.91 → 356.02 (+9.4%) | 5032.37 → 5032.75 (0.0%) |
| Links · Raster | 120.00 → 79.82 (**+33.5%**) | 2380.79 → 2380.69 (0.0%) |
| Links · OpenGL | 233.20 → 186.90 (+19.9%) | 2382.08 → 2382.17 (0.0%) |
| Copies · Raster | 111.02 → 113.20 (-2.0%) | 2380.86 → 2380.67 (0.0%) |
| Copies · OpenGL | 239.98 → 230.66 (+3.9%) | 2382.01 → 2381.59 (0.0%) |
| Resize · Raster | 449.63 → 268.92 (**+40.2%**) | 2383.35 → 2382.53 (0.0%) |
| Resize · OpenGL | 432.79 → 351.71 (+18.7%) | 2389.50 → 2387.06 (+0.1%) |
| 96 JPEG decodes | 334.89 → 333.73 (+0.3%) | 335.70 → 335.25 (+0.1%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.92 → 0.80 (+12.4%) |
| Links · OpenGL | 13.69 → 2.27 (**+83.4%**) |
| Copies · Raster | 0.81 → 0.78 (+3.7%) |
| Copies · OpenGL | 12.89 → 2.32 (**+82.0%**) |
| Resize · Raster | 4.44 → 2.84 (**+36.0%**) |
| Resize · OpenGL | 0.95 → 1.03 (-7.9%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 32.50 → 32.55 (-0.1%) | 233.27 → 229.48 (+1.6%) | 97.52 → 89.08 (+8.7%) |
| Video · Auto | 32.28 → 32.58 (-0.9%) | 259.94 → 256.31 (+1.4%) | 184.88 → 185.52 (-0.3%) |
| Video · OpenGL | 32.33 → 32.51 (-0.6%) | 210.64 → 210.62 (0.0%) | 155.10 → 151.06 (+2.6%) |
| Links · Raster | 32.02 → 32.11 (-0.3%) | 32.03 → 31.71 (+1.0%) | 35.89 → 31.71 (+11.6%) |
| Links · OpenGL | 31.97 → 32.00 (-0.1%) | 70.82 → 70.29 (+0.8%) | 71.36 → 70.89 (+0.7%) |
| Copies · Raster | 28.11 → 32.10 (-14.2%) | 32.04 → 33.64 (-5.0%) | 32.05 → 37.47 (-16.9%) |
| Copies · OpenGL | 32.04 → 32.05 (0.0%) | 70.81 → 72.40 (-2.2%) | 71.36 → 72.93 (-2.2%) |
| Resize · Raster | 32.38 → 32.41 (-0.1%) | 35.50 → 36.35 (-2.4%) | 33.30 → 34.10 (-2.4%) |
| Resize · OpenGL | 32.44 → 32.36 (+0.2%) | 70.02 → 73.64 (-5.2%) | 68.32 → 71.96 (-5.3%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 0.00 → 0.00 | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.61 → 16.63 (-0.1%) | 17.42 → 17.32 (+0.6%) |
| 10k files · OpenGL | 16.64 → 16.65 (0.0%) | 17.43 → 17.34 (+0.5%) |
| 10k files · Software | 16.66 → 16.67 (-0.1%) | 17.44 → 17.45 (-0.1%) |
| 1M synthetic · Vulkan | 16.64 → 16.64 (0.0%) | 17.35 → 17.32 (+0.2%) |
| 1M synthetic · OpenGL | 16.65 → 16.64 (+0.1%) | 17.46 → 17.36 (+0.6%) |
| 1M synthetic · Software | 16.65 → 16.67 (-0.1%) | 17.53 → 17.38 (+0.8%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 9 | 11 | 0 | 0 |
| Desktop memory in MiB | 0 | 10 | 8 | 0 |
| Qt Quick startup in ms | 12 | 0 | 0 | 0 |
| Qt Quick frame submission in ms | 1 | 11 | 0 | 0 |
| Qt Quick memory and idle work | 5 | 9 | 0 | 4 |
| Preview and grid latency in ms | 7 | 8 | 3 | 0 |
| Rendering CPU time and wall time in ms | 2 | 7 | 2 | 9 |
| Grid and resize input to paint in ms | 3 | 2 | 1 | 0 |
| Preview and grid PSS in MiB | 0 | 10 | 17 | 0 |
| Video frame drops | 0 | 0 | 0 | 6 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**39 of 138** variable measurements reached the goal. The 31 checks are separate. Percentages use unrounded medians.

# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

All workloads compare `91651ee` with `deaf30a`. The [desktop timings](samples.csv) use 20 pairs per task. [Memory](memory.csv), [Qt Quick](quick.json) and [media](media.json) use five pairs per workload.

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 64.85 → 62.04 (+4.3%) | 64.89 → 62.07 (+4.3%) | 13/20 | 0/20 |
| Launch, 10,000 files | 76.61 → 63.82 (+16.7%) | 76.64 → 63.87 (+16.7%) | 19/20 | 0/20 |
| Enter large folder | 15.62 → 10.38 (**+33.5%**) | 15.65 → 10.42 (**+33.4%**) | 20/20 | 14/20 |
| Back | 5.69 → 4.56 (+19.8%) | 5.71 → 4.61 (+19.2%) | 17/20 | 7/20 |
| Forward | 14.49 → 9.59 (**+33.9%**) | 14.52 → 9.67 (**+33.4%**) | 20/20 | 13/20 |
| Filter | 4.78 → 3.33 (**+30.4%**) | 4.82 → 3.40 (+29.5%) | 20/20 | 11/20 |
| Clear filter | 3.62 → 2.39 (**+33.9%**) | 3.70 → 2.43 (**+34.1%**) | 18/20 | 14/20 |
| Show hidden | 3.73 → 2.66 (+28.7%) | 3.78 → 2.70 (+28.6%) | 19/20 | 9/20 |
| Hide hidden | 3.61 → 2.49 (**+30.9%**) | 3.65 → 2.53 (**+30.7%**) | 20/20 | 14/20 |
| Reverse name sort | 5.88 → 2.93 (**+50.1%**) | 5.90 → 2.98 (**+49.5%**) | 20/20 | 17/20 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 17.27 → 17.38 (-0.6%) | 12.19 → 12.29 (-0.8%) | 50.48 → 50.63 (-0.3%) |
| 100,000 files | 27.31 → 20.55 (+24.8%) | 22.21 → 15.43 (**+30.5%**) | 60.65 → 53.96 (+11.0%) |
| After large folder | 17.36 → 17.43 (-0.4%) | 12.26 → 12.31 (-0.4%) | 50.67 → 50.86 (-0.4%) |
| Image grid | 26.35 → 18.58 (+29.5%) | 21.21 → 13.46 (**+36.6%**) | 59.89 → 52.33 (+12.6%) |
| Back to details | 23.12 → 18.24 (+21.1%) | 17.96 → 13.10 (+27.1%) | 56.75 → 51.95 (+8.5%) |
| After images | 23.16 → 18.28 (+21.1%) | 18.02 → 13.15 (+27.0%) | 56.80 → 52.00 (+8.5%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 188.40 → 119.17 (**+36.7%**) | 188.40 → 119.17 (**+36.7%**) |
| 10k files · OpenGL | 185.01 → 122.83 (**+33.6%**) | 185.01 → 122.83 (**+33.6%**) |
| 10k files · Software | 164.52 → 83.41 (**+49.3%**) | 164.52 → 83.41 (**+49.3%**) |
| 1M synthetic · Vulkan | 1198.48 → 190.11 (**+84.1%**) | 1198.48 → 190.11 (**+84.1%**) |
| 1M synthetic · OpenGL | 1185.46 → 234.48 (**+80.2%**) | 1185.46 → 234.48 (**+80.2%**) |
| 1M synthetic · Software | 1147.23 → 174.88 (**+84.8%**) | 1147.23 → 174.88 (**+84.8%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.502 → 0.245 (**+51.1%**) | 0.735 → 0.511 (**+30.4%**) |
| 10k files · OpenGL | 0.350 → 0.180 (**+48.7%**) | 0.574 → 0.416 (+27.6%) |
| 10k files · Software | 1.142 → 0.545 (**+52.3%**) | 1.572 → 0.894 (**+43.1%**) |
| 1M synthetic · Vulkan | 0.331 → 0.243 (+26.6%) | 0.741 → 0.503 (**+32.1%**) |
| 1M synthetic · OpenGL | 0.353 → 0.183 (**+48.1%**) | 0.557 → 0.434 (+22.2%) |
| 1M synthetic · Software | 1.196 → 0.701 (**+41.4%**) | 1.611 → 1.020 (**+36.7%**) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 59.43 → 39.98 (**+32.7%**) | 151.24 → 127.23 (+15.9%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 76.07 → 57.13 (+24.9%) | 183.38 → 159.64 (+12.9%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 60.49 → 41.15 (**+32.0%**) | 124.53 → 100.62 (+19.2%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 122.20 → 55.85 (**+54.3%**) | 214.11 → 143.02 (**+33.2%**) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 138.78 → 74.00 (**+46.7%**) | 246.23 → 176.76 (+28.2%) | 0.00 → 0.00 |
| 1M synthetic · Software | 123.41 → 57.94 (**+53.0%**) | 187.48 → 117.29 (**+37.4%**) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 53.15 → 49.98 (+6.0%) | 124.68 → 61.91 (**+50.3%**) |
| Video · Auto | 50.97 → 50.38 (+1.2%) | 142.86 → 83.37 (**+41.6%**) |
| Video · OpenGL | 54.97 → 53.33 (+3.0%) | 436.18 → 332.15 (+23.9%) |
| Links · Raster | 55.80 → 49.37 (+11.5%) | 35.97 → 8.63 (**+76.0%**) |
| Links · OpenGL | 51.47 → 51.51 (-0.1%) | 173.67 → 109.66 (**+36.9%**) |
| Copies · Raster | 49.74 → 50.24 (-1.0%) | 34.73 → 9.23 (**+73.4%**) |
| Copies · OpenGL | 52.63 → 54.26 (-3.1%) | 179.21 → 108.56 (**+39.4%**) |
| Resize · Raster | 51.43 → 49.75 (+3.3%) | 92.41 → 35.54 (**+61.5%**) |
| Resize · OpenGL | 50.81 → 48.47 (+4.6%) | 128.69 → 69.96 (**+45.6%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4859.36 → 4909.80 (-1.0%) | 5020.11 → 5018.72 (0.0%) |
| Video · Auto | 3051.28 → 2936.26 (+3.8%) | 5020.58 → 5020.23 (0.0%) |
| Video · OpenGL | 446.66 → 334.43 (+25.1%) | 5032.32 → 5018.88 (+0.3%) |
| Links · Raster | 110.87 → 73.28 (**+33.9%**) | 2380.83 → 2380.86 (0.0%) |
| Links · OpenGL | 235.39 → 169.89 (+27.8%) | 2381.96 → 2382.18 (0.0%) |
| Copies · Raster | 107.62 → 78.26 (+27.3%) | 2380.54 → 2380.79 (0.0%) |
| Copies · OpenGL | 218.53 → 178.01 (+18.5%) | 2381.87 → 2381.84 (0.0%) |
| Resize · Raster | 441.26 → 275.75 (**+37.5%**) | 2383.38 → 2382.19 (+0.1%) |
| Resize · OpenGL | 415.69 → 320.25 (+23.0%) | 2393.13 → 2387.42 (+0.2%) |
| 96 JPEG decodes | 329.42 → 332.21 (-0.8%) | 330.52 → 333.61 (-0.9%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.82 → 0.72 (+12.0%) |
| Links · OpenGL | 12.85 → 2.06 (**+83.9%**) |
| Copies · Raster | 0.79 → 0.76 (+4.0%) |
| Copies · OpenGL | 13.08 → 2.13 (**+83.8%**) |
| Resize · Raster | 4.33 → 2.87 (**+33.8%**) |
| Resize · OpenGL | 0.90 → 0.96 (-6.6%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 29.85 → 30.14 (-1.0%) | 226.85 → 188.13 (+17.1%) | 82.36 → 73.55 (+10.7%) |
| Video · Auto | 29.99 → 29.91 (+0.3%) | 246.88 → 187.92 (+23.9%) | 169.33 → 101.99 (**+39.8%**) |
| Video · OpenGL | 29.98 → 30.05 (-0.2%) | 200.13 → 112.62 (**+43.7%**) | 141.47 → 95.92 (**+32.2%**) |
| Links · Raster | 29.57 → 29.71 (-0.5%) | 29.53 → 27.26 (+7.7%) | 33.44 → 27.26 (+18.5%) |
| Links · OpenGL | 29.62 → 29.68 (-0.2%) | 64.13 → 63.80 (+0.5%) | 64.58 → 64.22 (+0.5%) |
| Copies · Raster | 29.54 → 29.68 (-0.5%) | 29.60 → 27.58 (+6.8%) | 33.51 → 31.11 (+7.2%) |
| Copies · OpenGL | 29.63 → 29.64 (0.0%) | 64.07 → 65.16 (-1.7%) | 64.57 → 65.66 (-1.7%) |
| Resize · Raster | 29.89 → 29.94 (-0.2%) | 33.04 → 33.79 (-2.3%) | 30.82 → 31.71 (-2.9%) |
| Resize · OpenGL | 29.87 → 29.90 (-0.1%) | 66.96 → 67.02 (-0.1%) | 65.20 → 65.21 (0.0%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 2.00 → 1.00 (**+50.0%**) | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.67 → 16.67 (0.0%) | 17.40 → 17.49 (-0.5%) |
| 10k files · OpenGL | 16.66 → 16.65 (0.0%) | 17.36 → 17.76 (-2.3%) |
| 10k files · Software | 16.66 → 16.65 (+0.1%) | 17.46 → 17.28 (+1.0%) |
| 1M synthetic · Vulkan | 16.65 → 16.63 (+0.1%) | 17.35 → 17.58 (-1.3%) |
| 1M synthetic · OpenGL | 16.63 → 16.66 (-0.2%) | 17.43 → 17.55 (-0.7%) |
| 1M synthetic · Software | 16.71 → 16.65 (+0.4%) | 17.57 → 17.27 (+1.7%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 11 | 9 | 0 | 0 |
| Desktop memory in MiB | 2 | 10 | 6 | 0 |
| Qt Quick startup in ms | 12 | 0 | 0 | 0 |
| Qt Quick frame submission in ms | 9 | 3 | 0 | 0 |
| Qt Quick memory and idle work | 9 | 5 | 0 | 4 |
| Preview and grid latency in ms | 8 | 7 | 3 | 0 |
| Rendering CPU time and wall time in ms | 2 | 6 | 3 | 9 |
| Grid and resize input to paint in ms | 3 | 2 | 1 | 0 |
| Preview and grid PSS in MiB | 3 | 10 | 14 | 0 |
| Video frame drops | 1 | 0 | 0 | 5 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**60 of 139** variable measurements reached the goal. The 30 checks are separate. Percentages use unrounded medians.

## Video playback by round

Each cell lists all five rounds for the reference → candidate. A median of zero can hide intermittent dropped frames.

| Mode | Renderer drops | Decoder drops | Paint events |
| --- | --- | --- | --- |
| Video · Off | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 301, 301, 301, 301, 301 → 301, 301, 301, 301, 301 |
| Video · Auto | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 300, 300, 300, 300, 300 → 300, 300, 301, 301, 301 |
| Video · OpenGL | 5, 1, 5, 0, 2 → 0, 0, 4, 1, 2 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 295, 300, 295, 300, 299 → 300, 300, 296, 300, 298 |

## Distinct-image control

This additional workload uses 81 different 4K frames. The two original grids use the same image for every thumbnail. This control shows how performance changes when the grid cannot reuse decoded images. It is separate from the original score.

## Distinct images in ms

| Workload | Listing | Ready | CPU | Elapsed | Paint p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Distinct · Raster | 49.49 → 49.44 (+0.1%) | 36.84 → 20.00 (**+45.7%**) | 110.16 → 105.81 (+3.9%) | 2380.95 → 2380.86 (0.0%) | 0.79 → 0.73 (+7.9%) |
| Distinct · OpenGL | 54.43 → 51.10 (+6.1%) | 177.82 → 104.27 (**+41.4%**) | 220.75 → 210.43 (+4.7%) | 2381.63 → 2381.47 (0.0%) | 12.80 → 2.11 (**+83.5%**) |

## Distinct image PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Distinct · Raster | 29.59 → 29.64 (-0.2%) | 29.60 → 28.79 (+2.7%) | 29.61 → 27.46 (+7.3%) |
| Distinct · OpenGL | 29.55 → 29.72 (-0.6%) | 64.08 → 65.79 (-2.7%) | 64.56 → 66.29 (-2.7%) |

# Portiko before and after

Timing and resource cells show the baseline median → candidate median and the percentage reduction. Positive values mean less time, memory or work. **Bold** marks reductions of at least 30%. A zero baseline has no percentage. [Method, revisions and raw data](README.md).

All workloads compare `91651ee` with `641e0a9`. The [desktop timings](samples.csv) use 20 pairs per task. [Memory](memory.csv), [Qt Quick](quick.json) and [media](media.json) use five pairs per workload.

![Reduction in median desktop latency with the 30% goal marked](desktop.svg)

## Desktop latency in ms

The last two columns count matched rounds using the time to display both names and count. The percentage beside each time compares the two medians across all rounds.

| Workload | Names visible | Names and count | Quicker | At least 30% less time |
| --- | ---: | ---: | ---: | ---: |
| Launch, 100 files | 64.59 → 61.43 (+4.9%) | 64.61 → 61.46 (+4.9%) | 18/20 | 1/20 |
| Launch, 10,000 files | 75.40 → 65.62 (+13.0%) | 75.43 → 65.66 (+13.0%) | 19/20 | 0/20 |
| Enter large folder | 15.38 → 9.06 (**+41.1%**) | 15.40 → 9.09 (**+41.0%**) | 20/20 | 18/20 |
| Back | 5.63 → 3.94 (**+30.0%**) | 5.66 → 4.00 (+29.3%) | 18/20 | 8/20 |
| Forward | 15.75 → 9.17 (**+41.8%**) | 15.79 → 9.20 (**+41.7%**) | 20/20 | 18/20 |
| Filter | 4.72 → 2.75 (**+41.8%**) | 4.78 → 2.79 (**+41.7%**) | 20/20 | 17/20 |
| Clear filter | 3.64 → 2.35 (**+35.3%**) | 3.69 → 2.40 (**+35.0%**) | 19/20 | 13/20 |
| Show hidden | 3.67 → 2.64 (+28.2%) | 3.70 → 2.68 (+27.7%) | 20/20 | 7/20 |
| Hide hidden | 3.59 → 2.41 (**+32.9%**) | 3.62 → 2.45 (**+32.5%**) | 20/20 | 14/20 |
| Reverse name sort | 5.88 → 2.88 (**+51.1%**) | 5.91 → 2.95 (**+50.1%**) | 20/20 | 17/20 |

## Desktop memory in MiB

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| Startup | 17.24 → 17.23 (+0.1%) | 12.07 → 12.06 (+0.1%) | 50.53 → 50.75 (-0.4%) |
| 100,000 files | 27.32 → 18.32 (**+32.9%**) | 22.17 → 13.14 (**+40.7%**) | 60.77 → 51.97 (+14.5%) |
| After large folder | 17.34 → 17.31 (+0.2%) | 12.14 → 12.14 (0.0%) | 50.73 → 50.96 (-0.5%) |
| Image grid | 26.00 → 18.53 (+28.7%) | 20.84 → 13.35 (**+35.9%**) | 59.62 → 52.37 (+12.2%) |
| Back to details | 22.86 → 18.15 (+20.6%) | 17.66 → 12.97 (+26.5%) | 56.28 → 52.01 (+7.6%) |
| After images | 22.92 → 18.20 (+20.6%) | 17.73 → 13.03 (+26.5%) | 56.34 → 52.06 (+7.6%) |

## Qt Quick startup in ms

| Workload | First rows | All rows |
| --- | ---: | ---: |
| 10k files · Vulkan | 225.71 → 162.45 (+28.0%) | 225.71 → 162.45 (+28.0%) |
| 10k files · OpenGL | 185.24 → 140.53 (+24.1%) | 185.24 → 140.53 (+24.1%) |
| 10k files · Software | 169.37 → 80.69 (**+52.4%**) | 169.37 → 80.69 (**+52.4%**) |
| 1M synthetic · Vulkan | 1158.81 → 192.11 (**+83.4%**) | 1158.81 → 192.11 (**+83.4%**) |
| 1M synthetic · OpenGL | 1243.20 → 208.64 (**+83.2%**) | 1243.20 → 208.64 (**+83.2%**) |
| 1M synthetic · Software | 1118.23 → 181.66 (**+83.8%**) | 1118.23 → 181.66 (**+83.8%**) |

## Qt Quick frame submission in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 0.423 → 0.243 (**+42.5%**) | 0.683 → 0.512 (+25.1%) |
| 10k files · OpenGL | 0.335 → 0.181 (**+45.9%**) | 0.588 → 0.385 (**+34.6%**) |
| 10k files · Software | 1.134 → 0.595 (**+47.5%**) | 1.609 → 0.876 (**+45.6%**) |
| 1M synthetic · Vulkan | 0.411 → 0.232 (**+43.5%**) | 0.733 → 0.484 (**+33.9%**) |
| 1M synthetic · OpenGL | 0.329 → 0.191 (**+42.1%**) | 0.589 → 0.402 (**+31.8%**) |
| 1M synthetic · Software | 1.083 → 0.658 (**+39.3%**) | 1.593 → 1.028 (**+35.5%**) |

## Qt Quick memory and idle work

| Workload | PSS in MiB | RSS in MiB | Idle frames in 1 s |
| --- | ---: | ---: | ---: |
| 10k files · Vulkan | 59.40 → 39.81 (**+33.0%**) | 151.15 → 126.90 (+16.0%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · OpenGL | 76.14 → 56.76 (+25.5%) | 183.48 → 159.36 (+13.1%) | 7.00 → 0.00 (**+100.0%**) |
| 10k files · Software | 60.51 → 40.83 (**+32.5%**) | 124.55 → 100.20 (+19.6%) | 0.00 → 0.00 |
| 1M synthetic · Vulkan | 122.37 → 50.47 (**+58.8%**) | 214.32 → 137.57 (**+35.8%**) | 0.00 → 0.00 |
| 1M synthetic · OpenGL | 139.31 → 68.01 (**+51.2%**) | 246.43 → 170.72 (**+30.7%**) | 0.00 → 0.00 |
| 1M synthetic · Software | 123.52 → 52.14 (**+57.8%**) | 187.61 → 111.51 (**+40.6%**) | 0.00 → 0.00 |

## Preview and grid latency in ms

| Workload | Initial listing | Preview or grid ready |
| --- | ---: | ---: |
| Video · Off | 53.92 → 53.10 (+1.5%) | 125.00 → 66.35 (**+46.9%**) |
| Video · Auto | 53.32 → 54.07 (-1.4%) | 146.15 → 97.28 (**+33.4%**) |
| Video · OpenGL | 53.14 → 60.21 (-13.3%) | 545.46 → 201.50 (**+63.1%**) |
| Links · Raster | 60.73 → 56.57 (+6.9%) | 35.81 → 9.18 (**+74.4%**) |
| Links · OpenGL | 51.38 → 49.90 (+2.9%) | 183.23 → 107.86 (**+41.1%**) |
| Copies · Raster | 50.71 → 49.48 (+2.4%) | 34.98 → 9.43 (**+73.0%**) |
| Copies · OpenGL | 53.63 → 50.03 (+6.7%) | 178.57 → 105.83 (**+40.7%**) |
| Resize · Raster | 56.46 → 52.16 (+7.6%) | 95.15 → 33.34 (**+65.0%**) |
| Resize · OpenGL | 58.09 → 54.13 (+6.8%) | 138.17 → 72.11 (**+47.8%**) |

## Rendering CPU time and wall time in ms

| Workload | Process CPU | Elapsed |
| --- | ---: | ---: |
| Video · Off | 4930.48 → 4759.62 (+3.5%) | 5020.05 → 5020.99 (0.0%) |
| Video · Auto | 3034.65 → 2397.63 (+21.0%) | 5020.46 → 5023.67 (-0.1%) |
| Video · OpenGL | 493.32 → 519.11 (-5.2%) | 5030.56 → 5032.71 (0.0%) |
| Links · Raster | 117.28 → 71.80 (**+38.8%**) | 2380.95 → 2380.75 (0.0%) |
| Links · OpenGL | 217.12 → 173.05 (+20.3%) | 2381.67 → 2381.55 (0.0%) |
| Copies · Raster | 111.21 → 77.00 (**+30.8%**) | 2380.86 → 2380.83 (0.0%) |
| Copies · OpenGL | 225.21 → 174.30 (+22.6%) | 2381.85 → 2381.97 (0.0%) |
| Resize · Raster | 436.04 → 245.12 (**+43.8%**) | 2383.64 → 2381.95 (+0.1%) |
| Resize · OpenGL | 407.87 → 313.10 (+23.2%) | 2387.53 → 2394.67 (-0.3%) |
| 96 JPEG decodes | 334.56 → 330.89 (+1.1%) | 335.79 → 331.69 (+1.2%) |

## Grid and resize input to paint in ms

| Workload | 95th percentile |
| --- | ---: |
| Links · Raster | 0.85 → 0.76 (+10.6%) |
| Links · OpenGL | 12.81 → 2.04 (**+84.0%**) |
| Copies · Raster | 0.75 → 0.72 (+4.0%) |
| Copies · OpenGL | 13.13 → 2.14 (**+83.7%**) |
| Resize · Raster | 4.23 → 2.51 (**+40.5%**) |
| Resize · OpenGL | 0.93 → 0.75 (+19.8%) |

## Preview and grid PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Video · Off | 29.95 → 30.02 (-0.3%) | 227.11 → 182.86 (+19.5%) | 82.78 → 74.00 (+10.6%) |
| Video · Auto | 29.88 → 29.95 (-0.2%) | 247.06 → 180.76 (+26.8%) | 176.54 → 105.68 (**+40.1%**) |
| Video · OpenGL | 29.92 → 29.95 (-0.1%) | 199.94 → 112.79 (**+43.6%**) | 144.26 → 96.17 (**+33.3%**) |
| Links · Raster | 29.59 → 29.66 (-0.2%) | 29.57 → 27.31 (+7.6%) | 29.63 → 27.50 (+7.2%) |
| Links · OpenGL | 29.55 → 29.74 (-0.6%) | 64.18 → 63.84 (+0.5%) | 64.60 → 64.27 (+0.5%) |
| Copies · Raster | 29.58 → 29.66 (-0.3%) | 29.58 → 27.57 (+6.8%) | 29.71 → 27.25 (+8.3%) |
| Copies · OpenGL | 29.72 → 29.71 (0.0%) | 64.22 → 65.23 (-1.6%) | 64.67 → 65.71 (-1.6%) |
| Resize · Raster | 30.07 → 26.24 (+12.8%) | 33.11 → 33.89 (-2.4%) | 30.85 → 35.50 (-15.1%) |
| Resize · OpenGL | 29.96 → 30.08 (-0.4%) | 63.02 → 67.02 (-6.4%) | 61.26 → 65.25 (-6.5%) |

## Video frame drops

| Workload | Renderer | Decoder |
| --- | ---: | ---: |
| Video · Off | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · Auto | 0.00 → 0.00 | 0.00 → 0.00 |
| Video · OpenGL | 5.00 → 8.00 (-60.0%) | 0.00 → 0.00 |

## Qt Quick frame intervals in ms

| Workload | Median | 95th percentile |
| --- | ---: | ---: |
| 10k files · Vulkan | 16.64 → 16.70 (-0.3%) | 17.41 → 17.64 (-1.3%) |
| 10k files · OpenGL | 16.65 → 16.66 (-0.1%) | 17.34 → 17.49 (-0.9%) |
| 10k files · Software | 16.70 → 16.65 (+0.3%) | 17.56 → 17.25 (+1.8%) |
| 1M synthetic · Vulkan | 16.63 → 16.70 (-0.4%) | 17.34 → 17.51 (-0.9%) |
| 1M synthetic · OpenGL | 16.67 → 16.69 (-0.1%) | 17.39 → 17.43 (-0.2%) |
| 1M synthetic · Software | 16.64 → 16.64 (0.0%) | 17.52 → 17.29 (+1.3%) |

## Progress toward the 30% goal

Each measurement pairs one workload with one metric. Checks cover the five-second clip, the 120 paced inputs, display frame intervals and counters that start at zero. The score includes unpaced JPEG elapsed time, all CPU timings, frame submission, paint latency, memory and every other variable metric. All values appear above.

| Table | ≥30% lower | <30% lower | Same or higher | Checks |
| --- | ---: | ---: | ---: | ---: |
| Desktop latency in ms | 13 | 7 | 0 | 0 |
| Desktop memory in MiB | 3 | 13 | 2 | 0 |
| Qt Quick startup in ms | 8 | 4 | 0 | 0 |
| Qt Quick frame submission in ms | 11 | 1 | 0 | 0 |
| Qt Quick memory and idle work | 10 | 4 | 0 | 4 |
| Preview and grid latency in ms | 9 | 7 | 2 | 0 |
| Rendering CPU time and wall time in ms | 3 | 7 | 1 | 9 |
| Grid and resize input to paint in ms | 3 | 3 | 0 | 0 |
| Preview and grid PSS in MiB | 3 | 11 | 13 | 0 |
| Video frame drops | 0 | 0 | 1 | 5 |
| Qt Quick frame intervals in ms | 0 | 0 | 0 | 12 |

**63 of 139** variable measurements reached the goal. The 30 checks are separate. Percentages use unrounded medians.

## Video playback by round

Each cell lists all five rounds for the reference → candidate. A median of zero can hide intermittent dropped frames.

| Mode | Renderer drops | Decoder drops | Paint events |
| --- | --- | --- | --- |
| Video · Off | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 301, 301, 301, 301, 301 → 301, 301, 301, 301, 301 |
| Video · Auto | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 300, 300, 300, 300, 300 → 300, 300, 300, 300, 300 |
| Video · OpenGL | 5, 10, 5, 0, 1 → 10, 8, 0, 8, 4 | 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0 | 296, 292, 296, 300, 300 → 291, 301, 300, 292, 296 |

## Distinct-image control

This additional workload uses 81 different 4K frames. The two original grids use the same image for every thumbnail. This control shows how performance changes when the grid cannot reuse decoded images. It is separate from the original score.

## Distinct images in ms

| Workload | Listing | Ready | CPU | Elapsed | Paint p95 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Distinct · Raster | 52.04 → 51.22 (+1.6%) | 33.26 → 20.90 (**+37.2%**) | 114.52 → 105.52 (+7.9%) | 2381.02 → 2380.84 (0.0%) | 0.87 → 0.76 (+12.9%) |
| Distinct · OpenGL | 49.37 → 50.66 (-2.6%) | 172.94 → 113.13 (**+34.6%**) | 217.57 → 202.32 (+7.0%) | 2381.77 → 2381.37 (0.0%) | 12.71 → 2.19 (**+82.8%**) |

## Distinct image PSS in MiB

| Workload | Initial listing | Active | After closing |
| --- | ---: | ---: | ---: |
| Distinct · Raster | 29.61 → 29.72 (-0.4%) | 29.60 → 28.79 (+2.7%) | 33.51 → 31.33 (+6.5%) |
| Distinct · OpenGL | 29.58 → 29.77 (-0.6%) | 64.05 → 65.92 (-2.9%) | 64.50 → 66.37 (-2.9%) |

## Directory worker

The [worker samples](scan.csv) time the Blood process from launch. The first timing ends when the caller has read 256 records. The desktop still has to decode, sort and paint them. These diagnostics are separate from the application score.

## Worker time in ms, 20 pairs

| Workload | First 256 records | Complete scan | Total CPU |
| --- | ---: | ---: | ---: |
| 1,000 files | 0.47 → 0.41 (+13.6%) | 0.80 → 0.75 (+6.4%) | 0.73 → 0.71 (+2.8%) |
| 10,000 files | 1.33 → 0.55 (**+58.4%**) | 3.41 → 2.65 (+22.3%) | 7.00 → 8.40 (-20.0%) |
| 100,000 files | 8.82 → 0.93 (**+89.4%**) | 33.12 → 16.30 (**+50.8%**) | 95.51 → 102.20 (-7.0%) |
| 200,000 files | 15.80 → 1.10 (**+93.0%**) | 64.69 → 31.17 (**+51.8%**) | 186.74 → 202.45 (-8.4%) |

## Worker memory halfway through the output in MiB, five pairs

| Workload | PSS | USS | RSS |
| --- | ---: | ---: | ---: |
| 100,000 files | 5.05 → 2.50 (**+50.6%**) | 5.05 → 2.49 (**+50.7%**) | 7.13 → 4.63 (**+35.1%**) |
| 200,000 files | 8.07 → 2.50 (**+69.0%**) | 8.06 → 2.50 (**+69.0%**) | 10.14 → 4.67 (**+53.9%**) |

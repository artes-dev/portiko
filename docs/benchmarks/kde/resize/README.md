# Resizing photos in the Inspector

[Original KDE comparison](kde.json) · [Previous commit comparison](control.json) · [Full benchmark suite](../names/results.md)

Dragging the Inspector divider while viewing a 4K photo used **42.4% less CPU time** with raster rendering than it did in `91651ee`. The 95th percentile time from input to paint fell **39.0%**, from 4.14 to 2.53 ms. OpenGL had the lowest absolute latency at 0.74 ms. Its reductions in CPU time and latency were smaller at 26.8% and 23.8%.

**Four of 14 performance measurements fell by at least 30%.** These were image readiness on both renderers, raster CPU time and raster paint latency. Raster proportional memory rose by 0.77 MiB while resizing and 2.55 MiB after closing the panel. OpenGL memory changed by less than 0.1 MiB. The two elapsed times check the fixed input schedule. This focused study leaves the full suite score unchanged.

## Original KDE comparison

These six paired rounds compare `91651ee` with `3ba1089`. They include earlier changes to preview scheduling and raster scaling. The separate control below isolates the latest changes to table painting and text layout.

Each cell shows the reference and candidate medians. Positive percentages mean less time or memory. **Bold** marks reductions of at least 30%. The latency column uses the median of six per-run 95th percentiles.

## KDE · Time in ms

| Workload | Initial listing | Image ready | CPU | Input to paint p95 | Elapsed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Raster | 50.32 → 50.88 (-1.1%) | 93.88 → 32.11 (**+65.8%**) | 435.74 → 250.80 (**+42.4%**) | 4.14 → 2.53 (**+39.0%**) | 2383.35 → 2382.28 (0.0%) |
| OpenGL | 51.14 → 50.57 (+1.1%) | 131.07 → 72.12 (**+45.0%**) | 409.74 → 299.98 (+26.8%) | 0.97 → 0.74 (+23.8%) | 2386.44 → 2389.52 (-0.1%) |

## KDE · PSS in MiB

| Workload | Initial listing | Resizing | After closing |
| --- | ---: | ---: | ---: |
| Raster | 30.59 → 30.64 (-0.1%) | 33.74 → 34.51 (-2.3%) | 31.60 → 34.15 (-8.1%) |
| OpenGL | 30.66 → 30.69 (-0.1%) | 68.32 → 68.26 (+0.1%) | 66.49 → 66.45 (0.0%) |

## Previous commit comparison

This second set of six paired rounds compares `49091a3` with `3ba1089`. The Details viewport keeps existing pixels when it resizes. Qt's header already schedules a repaint for cells affected by the stretching name column. The Inspector also uses Qt's cached preferred height when a selectable label fits on one line. Narrow and multiline labels still use Qt's wrapping layout.

The new build reduced the 95th percentile paint time in every pair on both renderers. Raster CPU time also fell in every pair. OpenGL CPU time was higher in three pairs and lower in three, with a 1.0% increase at the median. The control gives no clear evidence of an OpenGL CPU saving. Each trial recorded 120 paints. Both studies ran on a shared machine, so small timing and memory differences warrant caution.

## Control · Time in ms

| Workload | Initial listing | Image ready | CPU | Input to paint p95 | Elapsed |
| --- | ---: | ---: | ---: | ---: | ---: |
| Raster | 52.15 → 52.05 (+0.2%) | 33.36 → 32.22 (+3.4%) | 270.49 → 248.78 (+8.0%) | 2.87 → 2.60 (+9.5%) | 2382.10 → 2381.71 (0.0%) |
| OpenGL | 49.63 → 51.98 (-4.7%) | 69.54 → 70.22 (-1.0%) | 310.80 → 313.79 (-1.0%) | 0.88 → 0.74 (+16.1%) | 2386.77 → 2387.13 (0.0%) |

## Control · PSS in MiB

| Workload | Initial listing | Resizing | After closing |
| --- | ---: | ---: | ---: |
| Raster | 30.66 → 30.78 (-0.4%) | 34.42 → 34.58 (-0.5%) | 36.11 → 36.12 (0.0%) |
| OpenGL | 30.80 → 30.62 (+0.6%) | 68.26 → 68.24 (0.0%) | 66.45 → 66.41 (+0.1%) |

## Workload and checks

Both comparisons ran in one private KWin session on a 1680 × 1050 virtual display with Qt 6.12.1 and Fusion. The machine ran CachyOS on a Ryzen AI Max+ 395 with Radeon 8060S graphics. Each comparison generated its own 3840 × 2160 JPEG and used the same folder for both builds. Each renderer had one warm-up pair and six measured pairs, alternating which build ran first. All recorded trials are included.

The [widget probe](../../../../tests/render_benchmark.cpp) opens a 1280 × 800 window. The listing timer starts before Qt application construction. The readiness timer starts at selection and ends when the Inspector has decoded the image. After settling, the probe moves the divider in 120 steps at 20 ms intervals, first widening the Inspector and then narrowing it. The CPU measurement covers all threads. Paint latency includes Qt event handling until the paint is observed. It excludes any subsequent wait for the display to present the image. Proportional set size (PSS) apportions shared resident memory and excludes dedicated GPU memory.

I also compared the previous and current windows on a private Xvfb display. All 56 raster screenshot pairs matched pixel for pixel across 14 layouts, left-to-right and right-to-left interfaces, and 100% and 130% scaling. The checks included scrolling, long text and mixed-language metadata. Forcing a full repaint after resizing produced identical pixels. An automated [label test](../../../../tests/media_checks.hpp) compares wrapping heights with Qt across widths, fonts and writing systems.

## How to reproduce

From a checkout that contains the resize probe, use the [benchmark dependencies](../../../guide.md#reproduce-the-comparison) and the [Qt desktop build requirements](../../../../INSTALL.md#requirements-and-storage). The probe also needs KWin, FFmpeg and a hardware OpenGL driver. Keep the three builds in separate directories.

```sh
tmp=$(mktemp -d)
for rev in 91651ee 49091a3 3ba1089; do
    git worktree add --detach "$tmp/$rev" "$rev"
    make -C "$tmp/$rev" all build/render-benchmark
done
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion \
    bash -ec '
        for rev in 91651ee 49091a3; do
            python3 scripts/benchmark_pair.py resize "$1/$rev" "$1/$rev.json" \
                --candidate "$1/3ba1089" --rounds 6
        done
    ' bash "$tmp"
for rev in 91651ee 49091a3 3ba1089; do
    git worktree remove "$tmp/$rev"
done
printf 'Samples in %s\n' "$tmp"
```

Run `python3 tests/benchmark_targets.py` to check the published tables, pair order, renderer and input stream against the recorded samples.

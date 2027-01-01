# 4K playback in the Inspector

[Standard trials](previews.json) · [Raster paint control](paints.json) · [Previous complete study](../names/results.md)

In Automatic mode, Portiko used **19.8% less CPU time** to play the five-second clip. The first frame appeared **41.9% sooner**. Software and automatic playback reported no dropped frames. OpenGL dropped one frame in total across six runs on the candidate and 19 on the reference.

## What changed

For raster video, a single worker converts the next frame to the size of the preview. Qt can keep painting the displayed frame and handling input. Each preview has at most one conversion in progress. When the player closes, it waits for that conversion before freeing the renderer.

Portiko asks mpv to start with a single zimg scaling thread and keeps the same scaling filter. If three consecutive conversions each consume at least 75% of a frame period, it asks mpv to choose the thread count automatically. That threshold uses the reported video frame rate bounded to 24–240 fps. A display buffer over 8 MiB also restores automatic scaling and uses a single image. The OpenGL rendering path and audio controls are unchanged by this patch.

## Standard trials against the original KDE build

These runs compare `91651ee` → `06dcd9f`. For each mode we discarded one warm-up per build, then ran six pairs in alternating order. Every trial played the same five-second 3840 × 2160 H.264 clip at 60 fps in a fresh process. Automatic used VA-API with copy-back, OpenGL used VA-API directly, and Off used software decoding. The regular benchmark used the original render probe in each checkout. The private KWin display was 1680 × 1050 with the Qt Fusion style.

The tables compare medians. Positive percentages mean less time or memory. **Bold** marks a reduction of at least 30%. The first-frame time starts when selecting the video. Process CPU includes all threads. Elapsed playback is a duration check.

## Standard playback in ms

| Workload | Initial listing | Preview ready | CPU | Elapsed |
| --- | ---: | ---: | ---: | ---: |
| Off | 50.12 → 52.17 (-4.1%) | 126.49 → 64.23 (**+49.2%**) | 4924.18 → 4741.53 (+3.7%) | 5019.98 → 5020.28 (0.0%) |
| Automatic | 50.65 → 49.89 (+1.5%) | 140.65 → 81.77 (**+41.9%**) | 2997.43 → 2403.13 (+19.8%) | 5020.18 → 5023.00 (-0.1%) |
| OpenGL | 51.25 → 52.66 (-2.7%) | 608.71 → 404.89 (**+33.5%**) | 419.74 → 302.34 (+28.0%) | 5032.78 → 5032.67 (0.0%) |

## Proportional memory in MiB

| Workload | Initial listing | Playback | After closing |
| --- | ---: | ---: | ---: |
| Off | 30.58 → 28.72 (+6.1%) | 228.04 → 183.97 (+19.3%) | 79.94 → 75.00 (+6.2%) |
| Automatic | 30.69 → 28.68 (+6.5%) | 248.80 → 182.45 (+26.7%) | 173.86 → 107.34 (**+38.3%**) |
| OpenGL | 30.54 → 30.69 (-0.5%) | 201.76 → 114.55 (**+43.2%**) | 146.67 → 97.87 (**+33.3%**) |

Seven of the 19 variable video measurements reached 30%. Nine improved by less, and three were unchanged or higher. Eight checks covered the playback durations and counters that started at zero. The [complete study](../names/README.md) also measured desktop, grid and Qt Quick performance at an earlier revision. These results cover playback only.

## Playback by round

| Mode | Renderer drops | Decoder drops | Paint events |
| --- | --- | --- | --- |
| Off | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 301, 301, 301, 301, 301, 301 → 301, 301, 301, 301, 301, 301 |
| Automatic | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 300, 300, 300, 300, 300, 300 → 300, 300, 300, 300, 301, 301 |
| OpenGL | 1, 1, 1, 1, 8, 7 → 0, 1, 0, 0, 0, 0 | 0, 0, 0, 0, 0, 0 → 0, 0, 0, 0, 0, 0 | 300, 300, 300, 300, 292, 293 → 300, 300, 300, 300, 300, 300 |

The counts above are in trial order. Paint events include redraws and can exceed the clip's 300 frames. OpenGL readiness varied from 190 to 644 ms on the candidate. In the fifth pair its playback took 5.43 seconds. The earlier code also had an outlier at 5.23 seconds in the sixth pair. The new worker runs only for raster playback, so differences between the OpenGL builds also reflect earlier changes and run-to-run variation.

## Effect of the video worker

This control compares `36b4dd2` → `06dcd9f`, immediately before and after the worker change. Both builds use identical additional instrumentation, with one warm-up and three measured pairs per workload. Each pair checks that the two paused first frames have identical dimensions and RGB pixels. This checks the initial image only. The media tests separately exercise playback, seeking, orientation, resizing, replay, fullscreen and closing during conversion.

## Raster control in ms

| Workload | GUI paint p95 | CPU | Elapsed |
| --- | ---: | ---: | ---: |
| Off | 2.828 → 0.024 (**+99.1%**) | 4899.53 → 4735.28 (+3.4%) | 5018.12 → 5020.17 (0.0%) |
| Automatic | 3.589 → 0.023 (**+99.4%**) | 2936.99 → 2404.49 (+18.1%) | 5020.39 → 5023.20 (-0.1%) |
| Automatic fullscreen | 2.612 → 0.527 (**+79.8%**) | 6136.87 → 3127.85 (**+49.0%**) | 5020.30 → 5025.15 (-0.1%) |

GUI paint p95 is the median of each run's 95th percentile time inside the canvas paint event. It excludes background conversion, the wait for a frame and compositor presentation. Process CPU includes conversion. The extra control stays separate from the standard results.

In the 305 × 171 Inspector, Automatic mode spent 18.1% less process CPU time. At 1680 × 944 fullscreen the saving rose to 49.0%. All nine pairs matched the initial RGB image, and both builds reported zero decoder and renderer drops in every control run.

## Reproduction

Use the [desktop build requirements](../../../../INSTALL.md#requirements-and-storage), Python 3, KWin, FFmpeg with libx264 and libmpv. Run from the checkout containing the probes. The three application worktrees pin the source used for the measurements. All test windows stay on private KWin displays.

```bash
tmp=$(mktemp -d)
for rev in 91651ee 36b4dd2 06dcd9f; do
  git worktree add --detach "$tmp/$rev" "$rev"
  make -C "$tmp/$rev" build/bloodfile build/brand.cpp
done
for rev in 91651ee 06dcd9f; do
  make -C "$tmp/$rev" all build/render-benchmark
done
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion \
  python3 scripts/benchmark_pair.py previews "$tmp/91651ee" "$tmp/previews.json" \
  --candidate "$tmp/06dcd9f" --rounds 6
dbus-run-session -- bash scripts/benchmark_wayland.sh \
  python3 scripts/benchmark_video_paint.py "$tmp/36b4dd2" "$tmp/06dcd9f" "$tmp/paints.json"
for rev in 91651ee 36b4dd2 06dcd9f; do
  git worktree remove "$tmp/$rev"
done
echo "$tmp"
```

The two JSON files are in the directory printed by the last command. Run `python3 tests/benchmark_targets.py` to check the published tables against their samples.

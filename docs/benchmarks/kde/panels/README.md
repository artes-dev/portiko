# Portiko performance on KDE

[Tables and chart](results.md) · [Desktop](navigation.csv) · [Memory](navigation-memory.csv) · [Qt Quick](rows.json) · [Thumbnails](thumbnails.json) · [Resizing](rendering.json) · [Video](previews.json) · [Environment](navigation.json)

**59 of 138 performance measurements reached the 30% goal.** Another 55 improved by less than 30%, and 24 stayed the same or got worse. All 31 correctness checks passed in the scored runs. Both builds dropped frames in an earlier OpenGL session.

Every pair compares a candidate with the KDE build at `91651ee`. Each rerun measured both builds again. The score uses the most recent complete set of pairs for each workload.

| Candidate | Workloads | Pairs per workload |
| --- | --- | ---: |
| `21ba68f` | Photo resizing | 3 |
| `7904c10` | All three video modes after the decoder change | 6 |
| `9a369bf` | Six Qt Quick workloads after the software rendering change | 5 |
| `f8787e9` | Grid scrolling and JPEG decoding after thumbnail sharing | 5 |
| `b5b5755` | Desktop latency after updating the layout and directory model | 20 |
| `b5b5755` | Desktop memory with the new size column and reverse index | 5 |

The original study scored 52 of 138 with one correctness warning. The video update brought that to 55 with no warnings, and the Qt Quick update brought it to 58. The thumbnail update reached 59. The desktop update kept that total. Private memory for 100,000 files crossed 30%, while the time to hide dotfiles and display the new count slipped just below the line. We kept the [earlier desktop timings](samples.csv), [environment](environment.json), [thumbnail memory results](thumbnail-memory.csv), [original memory samples](memory.csv), [earlier video results](results.md#earlier-video-timings-in-ms), [earlier Qt Quick measurements](quick.json) and [original grid trials](rendering.json).

The [previous measurements](../paint/README.md) cover the icon and thumbnail changes. They had 139 scored measurements because the median reference OpenGL frame drop count was one. This time it was zero, so the same rule treats it as a correctness check.

## Desktop results

All ten tasks took less time to display filenames and counts. Five reached the 30% goal for both milestones.

- Entering the large folder went from 15.02 to 10.33 ms. Forward took 30.1% less time and Back took 19.7% less.
- Filtering went from 4.96 to 2.93 ms. Clearing the filter took 31.6% less time. Reversing the sort went from 5.85 to 3.19 ms.
- Showing hidden files saved 27.8%. Hiding them saved 30.0% for filenames and 29.8% for filenames and counts. The latter met the target in the previous session. The median changed by just 0.05 ms between candidate runs.
- Startup improved by 14.6% in the large folder and 4.7% in the small one.

Nine of ten full-window screenshot pairs matched pixel for pixel. After clearing the filter, the only difference was the 1 × 18 px text cursor in the focused search field. The name and count regions matched in every case.

## Memory

With 100,000 files open, private memory fell **30.6%**, from 22.66 to 15.73 MiB. Proportional memory fell from 28.21 to 21.26 MiB (24.6%). Total resident memory fell from 61.22 to 54.46 MiB (11.0%). The files in this test are empty. Their sizes fit in one value per block. A directory of files with different sizes needs more space. All three empty-window startup measurements rose slightly, including resident memory from 50.54 to 50.73 MiB.

With the image grid open, private memory fell **35.5%**, from 20.85 to 13.45 MiB. Proportional memory fell 27.9% and total resident memory fell 12.2%. The fixture contains 512 independent copies of the same PNG. Each run scrolls 38 rows at 256 px and checks that the selection reached `0114.png`. A folder of distinct images cannot share decoded pixels this way. After returning to an empty folder, private memory fell from 18.02 to 13.15 MiB.

PSS divides shared pages across processes, USS counts private pages and RSS counts all resident pages. The latest memory and Qt Quick trials used independent copies of both builds' executables and application libraries. An interactive preview shared the candidate's 802 KiB Blood executable during the original memory test and at the start of the original Qt Quick suite. System libraries can still share pages with other applications. Treat small differences in PSS and USS with caution.

### When timestamps differ

A [separate diagnostic](metadata.csv) isolates the timestamp change from the rest of the application. It compares the previous directory model at `dbde6aa` with `21ba68f`. It builds one million rows, sorts by name, then reads and verifies every row's size and both timestamps. Each cell shows the median over six paired rounds, excluding round zero. Both versions returned identical checksums for each profile.

| Timestamps shared across rows | Peak RSS (MiB) | Append (ms) | Sort (ms) | Read and verify (ms) |
| --- | ---: | ---: | ---: | ---: |
| Both | 44.05 → 36.46 | 61.93 → 62.42 | 65.52 → 68.52 | 9.05 → 7.44 |
| Creation only | 43.79 → 39.94 | 61.15 → 63.99 | 65.65 → 66.91 | 9.31 → 10.75 |
| Neither | 43.79 → 44.20 | 61.03 → 67.64 | 67.26 → 72.49 | 8.87 → 11.60 |

The memory savings depend on repeated times. When every timestamp differed, the new model used 0.4 MiB more memory and took 6.6 ms longer to build. This is an in-memory model test. It excludes filesystem and display work and is separate from the application score.

## Qt Quick

All six workloads reached a complete listing at least 34.9% sooner. On the real folder, Vulkan cut median frame submission time by 50.0%, OpenGL by 42.0% and software by 49.8%. This clock measures Qt synchronization and recording. It excludes waiting for presentation on the 60 Hz display.

| Workload | Complete listing | Median submission | 95th percentile submission | Proportional memory |
| --- | ---: | ---: | ---: | ---: |
| Vulkan, 10,000 files | 187 → 114 ms | 0.471 → 0.235 ms | 0.761 → 0.503 ms | 61.40 → 41.26 MiB |
| OpenGL, 10,000 files | 187 → 122 ms | 0.349 → 0.202 ms | 0.553 → 0.415 ms | 76.86 → 57.20 MiB |
| Software, 10,000 files | 167 → 83 ms | 1.153 → 0.579 ms | 1.587 → 0.886 ms | 61.63 → 41.75 MiB |
| Vulkan, one million synthetic rows | 1,124 → 237 ms | 0.445 → 0.300 ms | 0.732 → 0.511 ms | 124.45 → 64.62 MiB |
| OpenGL, one million synthetic rows | 1,195 → 254 ms | 0.336 → 0.249 ms | 0.603 → 0.436 ms | 139.67 → 81.39 MiB |
| Software, one million synthetic rows | 1,120 → 210 ms | 1.162 → 0.643 ms | 1.585 → 0.980 ms | 124.42 → 65.71 MiB |

All four software submission measurements reached the target. The 95th percentile fell by 44.2% for real files and 38.2% for synthetic rows. In the [previous run](results.md#earlier-qt-quick-frame-submission-in-ms), the reductions were 9.4% for both. The new tests used short names and many repeated metadata values. Folders with unique sizes and timestamps have fewer opportunities to share images.

Three submission measurements missed the goal. OpenGL improved its 95th percentile by 25.0% on real files. On synthetic rows it improved the median by 26.0% and the 95th percentile by 27.7%. The row cache applies only to software rendering. Hardware results varied across sessions, including one fewer hardware timing above the threshold in this session. Resident memory savings for the real folder ranged from 13.2% to 19.6%. On synthetic rows Vulkan saved 30.2%, OpenGL 25.7% and software 33.8%.

Each candidate run submitted zero frames during the idle second and completed a 4,356-pixel scroll over 120 measured frames. The largest candidate 95th percentile frame interval was 17.70 ms.

## Desktop previews, grid and resizing

Eight of nine preview or grid readiness times improved by at least 30%. Initial folder display is measured separately and none of those nine times reached the goal.

![Median time reductions for hard links, independent copies and distinct photos on raster and OpenGL](grid.svg)

The clock starts when switching to the grid and stops when the visible thumbnails finish loading. Each folder contains 81 JPEG entries and one video. The first two workloads show one photograph, either as hard links or independent copies. The [additional control](results.md#distinct-image-control) uses 81 different frames from the same 4K clip. The harness checks that their encoded bytes differ. This control is separate so the original score remains comparable.

| Grid | Time to load visible thumbnails | CPU time during scrolling | 95th percentile input to paint |
| --- | ---: | ---: | ---: |
| Hard links, raster | 34.12 → 8.61 ms | 118.32 → 72.33 ms | 0.84 → 0.81 ms |
| Copies, raster | 34.42 → 10.00 ms | 111.95 → 79.17 ms | 0.82 → 0.72 ms |
| Distinct, raster | 34.70 → 20.16 ms | 110.39 → 109.60 ms | 0.79 → 0.74 ms |
| Hard links, OpenGL | 170.27 → 107.40 ms | 217.05 → 175.23 ms | 12.83 → 2.33 ms |
| Copies, OpenGL | 183.21 → 104.82 ms | 218.84 → 180.51 ms | 12.92 → 2.47 ms |
| Distinct, OpenGL | 170.15 → 107.41 ms | 217.25 → 213.94 ms | 12.74 → 2.48 ms |

All 60 measured scrolls completed 120 inputs and recorded 122–128 paint events. Raster CPU savings were 38.9% for hard links, 29.3% for independent copies and 0.7% for distinct images. On OpenGL, the 95th percentile input-to-paint delay fell by at least 80% across all three folders. Active OpenGL PSS increased 1.5% for copies and 2.5% for distinct images. The comparisons include all changes since `91651ee`, including parallel JPEG decoding and combining OpenGL redraws.

The standalone test still decodes all 96 JPEG thumbnails without sharing. Elapsed time rose 0.7%, from 333.50 to 335.80 ms. Raster photo resizing used 41.3% less CPU time and cut the 95th percentile paint delay by 34.2%.

## 4K video playback

The [new video trials](previews.json) compare `91651ee` with `7904c10`. Each mode has six measured pairs. Both builds took turns going first. We measured memory at the end of the five-second clip and again 500 ms after closing the Inspector. The process memory figures include the window, the player and its libraries. They exclude memory allocated solely on the GPU.

| Video mode | Preview ready | Process CPU time | Active PSS | PSS after closing |
| --- | ---: | ---: | ---: | ---: |
| Software | 125 → 62 ms | 4,881 → 4,853 ms | 225.22 → 186.39 MiB | 79.23 → 70.06 MiB |
| Automatic | 143 → 80 ms | 2,998 → 2,951 ms | 246.28 → 187.47 MiB | 179.03 → 102.78 MiB |
| OpenGL | 223 → 161 ms | 359 → 316 ms | 199.24 → 111.49 MiB | 152.28 → 95.01 MiB |

OpenGL used **44.0% less PSS** during playback and **37.6% less** after closing. Automatic retained **42.6% less** after closing. Software saved 17.2% during playback. CPU savings ranged from 0.6% to 11.9%. OpenGL preview readiness improved 27.7%, short of the 30% goal.

Both builds used VA-API with frame copies in Automatic, direct VA-API in OpenGL and software decoding in Off. All 36 measured playbacks ran for 5.018–5.034 seconds and recorded 300 or 301 paint events. Neither decoder nor renderer reported any dropped frames. The system's ten-second average of full memory stalls was zero before every measured run. The earlier drops were intermittent, so this result alone cannot establish that they are fixed under load.

### Video before the decoder changes

At `21ba68f`, software and automatic video previews were ready 48.2% and 44.1% sooner with zero dropped frames. OpenGL preview readiness improved by 19.2% and CPU time rose 4.6%. The OpenGL renderer dropped 2, 0 and 0 frames on the reference and 3, 1 and 5 on the candidate. The candidate failed the zero-median reference check.

We ran [six additional pairs](playback.json) while Portiko was also open on the interactive desktop. Both builds had four clean runs each. The reference dropped five frames in total and the candidate dropped ten. The [per-round drop counts and timing medians](results.md#opengl-video-follow-up) include both earlier sessions and the current comparison.

## What changed

- Both frontends store sizes and timestamps separately from filename offsets and file kinds. A block of 256 entries can share one value per field. When a value varies, only that field expands in that block. Large files and timestamps outside the 32-bit range still use full-width records.
- The desktop builds the reverse index from source rows to sorted rows on demand. Browsing needs only the forward mapping. Sorting and filtering invalidate the reverse mapping before restoring selections. The visible Details view lays out new rows before painting the status bar.
- Qt Quick loads the desktop menu definitions, dialogs, tooltip and rename editor on demand. The application keeps an opened menu available for reuse in its pane. This reduces startup work and shifts the first load of those controls to their first use.
- The desktop grid opens and checks each file before reusing a hard-linked thumbnail. It also compares independent copies of adjacent, same-sized PNG and JPEG images up to 512 KiB. It keeps one encoded image per grid and shares a decoded image only on an exact match of contents, format and requested size. On a miss the decoder reads the same bytes that were compared. Other files still stream directly from disk.
- On Vulkan and OpenGL, the toolbar, sidebar, column header and status bar can reuse textures during scrolling. They repaint when their contents change. The software renderer, fractional display scales and windows larger than 4,096 physical pixels in either dimension use the direct path. GPU texture storage is outside the scope of the process memory figures.
- At 100% scale, the software renderer keeps a filename image and a separate strip of metadata for each eligible detail row. It fills the gap without allocating an image across the full window. Rows can reuse matching metadata on alternating backgrounds. The cache releases the images when no row uses them. Qt draws selected, hovered, edited and shortened names as before. It also handles names outside printable ASCII, including those that need fallback fonts. The GPU backends keep their existing text rendering.
- Closing a split pane now detaches the file model before unloading the view, so Qt cancels any pending offscreen rows while their context still exists.
- Where supported, libmpv now uses one hardware decoding thread. The codec still chooses how many reference frames it needs. Software decoding keeps two threads. The clip, scaling, playback clock and frame drop policy are unchanged.
- On glibc, Portiko sets the memory mapping threshold to 1 MiB when it starts direct OpenGL or software video. This lets the allocator release large buffers separately. Automatic playback copies frames back to main memory and benefits from reusing those buffers. It keeps the system allocator settings on a fresh start. If Portiko has already adjusted them for another preview or the grid, it permits reuse up to 32 MiB while a copy-back player is open. These settings apply to the process. Portiko skips tuning when it detects a custom malloc configuration.

## Verification

At `b5b5755` the KDE layout, tabs, split view and slow-folder navigation checks passed with Vulkan and OpenGL on private KWin displays and with software rendering on Xvfb. The Qt Quick performance table still reports the paired measurements at `9a369bf`.

The desktop grid tests check that independent copies share one decoded image, same-size edits change the pixels, and corrupt files and symlinks fall back to icons. They also cover changes to hard-linked files, zoom, selection and switching folders while workers are running.

The [row comparisons](rows.csv) use `a440e4a` as the visual reference for `9a369bf`. Each build displayed the same 64 files at 1,280 × 800 logical pixels. The mixed folder includes a Git repository, multilingual filenames, combining marks, tabs, line breaks, very long names and different file sizes and dates. All 17 software captures matched pixel for pixel, including five at 130% scale. Across the ten hardware captures the largest difference was one level per 8-bit color channel. Qt reported missing OpenType support for one script in Noto Sans on both builds. The captures verify consistency with the previous build. They cannot establish that every glyph was available.

The scrolling test in `make gpu-check` separately compares the cached view against ordinary Qt text rendering at three positions. It checks the full window, including the clipped rows at both edges, the selection and the status bar.

The [image comparisons](screens.csv) used the previous build at `dbde6aa` as a visual reference. We captured details, custom columns, grid, inspector and menu bar views with a 64-file fixture. The captures were taken before the final change to split-pane teardown. Software rendering at 100% was pixel-identical in all five views. Vulkan at 130% differed by at most one level per 8-bit channel. At 100%, Vulkan and OpenGL differed by up to 19 levels at antialiased edges. The file rows in the default details view differed by at most one level. The CSV counts pixels whose absolute RGB difference was nonzero after conversion to grayscale.

The model checks exercise mapping after filtering and sorting, wide file sizes, a value change at the end of a block, timestamps wider than 32 bits, independently varying creation and modification times and appends to shared snapshots. The interaction tests open and reopen the file and background menus and settings, and exercise inline rename, tabs, split panes and navigation during slow scans.

The media tests ran in all four acceleration settings on a private KWin display. A four-second H.264 clip changes from red to blue halfway through a group of pictures. The test checks the actual paused frame at the start, after seeking to three seconds and after seeking back to one second. Other checks exercise audio, embedded cover art, rotation, playback, fullscreen, replay and selection changes. The H.264 test requires FFmpeg with libx264.

## Reproduction

Use the [workloads and commands from the original study](../README.md#reproduce) at `21ba68f` with `--runs 20` for the desktop test. Omit the `tails` follow-up and keep the reference worktree until all suites finish. Run each suite sequentially with clean profiles. The memory and Qt Quick suites use five rounds per workload. Rendering uses three rounds. Each measured workload alternates which build goes first.

The [goal table](results.md#progress-toward-the-30-goal) uses unrounded medians. It scores every variable time, resource measurement and counter with a positive baseline. The duration of the five-second video, the 120 timed inputs, the frame intervals of the 60 Hz display and zero-baseline counters are checks. First and complete rows are distinct measurements even when they appear in the same frame. Small differences can change sign between sessions, especially for CPU time, renderer drops and measurements affected by the number of Wayland buffers.

Run `python3 scripts/benchmark_kde_report.py --check docs/benchmarks/kde/panels` to verify the pairs and generated output. Add `--require-goal` to report each miss and fail if any target or check is unmet.

For the original video follow-up, keep the reference checkout and run this command at `21ba68f`.

```sh
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py playback "$base" "$out/playback.json" --rounds 6
```

Then use the same reference and output directory at `7904c10` to reproduce the updated video results. This measures all three playback paths in fresh processes, including new reference samples. Each pair uses the same 300-frame 4K H.264 clip. The harness warms up each build and mode once before recording.

```sh
make all build/render-benchmark
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py previews "$base" "$out/previews.json" --rounds 6
```

Run the Qt Quick suite at `9a369bf`. Use a clean build directory for each checkout so the benchmark executables are independent of any interactive previews. Generate the combined report with the current checkout's script after collecting all the data. Keep `quick.json` for the original measurements.

```sh
make gpu-probe
dbus-run-session -- bash scripts/benchmark_wayland.sh python3 scripts/benchmark_pair.py quick "$base" "$out/rows.json" --rounds 5
```

At `f8787e9`, rerun the grids, uncached decoder and all six memory measurements. Keep the prior files in the output directory. Use the current report script to combine and validate the results.

```sh
make all build/render-benchmark
dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion python3 scripts/benchmark_pair.py thumbnails "$base" "$out/thumbnails.json" --rounds 5
python3 scripts/memory.py "$base/build/bloodfile" build/bloodfile --runs 5 --output "$out/thumbnail-memory.csv"
python3 scripts/benchmark_kde_report.py "$out"
```

At `b5b5755`, rerun all desktop actions and memory workloads. Use separate copies for memory tests to avoid sharing application pages with running previews. The private display scripts leave the desktop session alone.

```sh
make all
bash scripts/benchmark.sh --baseline "$base" --runs 20
cp build/benchmark/comparison/environment.json "$out/navigation.json"
cp build/benchmark/comparison/samples.csv "$out/navigation.csv"
pair=$(mktemp -d)
mkdir -p "$pair/reference" "$pair/candidate"
cp -a "$base"/build/{bloodfile,libbloodfile-qt.so,plugins} "$pair/reference/"
cp -a build/{bloodfile,libbloodfile-qt.so,plugins} "$pair/candidate/"
python3 scripts/memory.py "$pair/reference/bloodfile" "$pair/candidate/bloodfile" --runs 5 --output "$out/navigation-memory.csv"
python3 scripts/benchmark_kde_report.py "$out"
```

The [visual check](../../../../tests/quick_rows.py) needs Python Pillow and a second probe built at `a440e4a`. Set `previous` to that checkout. The script returns an error if a software capture differs and reports the differences on hardware, where antialiasing varies between processes.

```sh
make -C "$previous" gpu-probe
dbus-run-session -- bash scripts/benchmark_wayland.sh python3 tests/quick_rows.py "$previous/build/gpu-test/portiko" > "$out/rows.csv"
```

To reproduce the directory model diagnostic with the [standalone test](../../../../tests/metadata_benchmark.cpp), run this Bash snippet from the repository root at a revision containing the test. The output columns match `metadata.csv`.

```bash
(
  set -eu
  tmp=$(mktemp -d)
  trap 'rm -r -- "$tmp"' EXIT
  for rev in dbde6aa 21ba68f; do
    mkdir "$tmp/$rev"
    git show "$rev:native/listing.hpp" > "$tmp/$rev/listing.hpp"
    g++ -O2 -std=c++20 -fPIC -I"$tmp/$rev" tests/metadata_benchmark.cpp \
      -o "$tmp/$rev/bench" $(pkg-config --cflags --libs Qt6Core)
  done
  echo 'round,profile,revision,append_ms,sort_ms,check_ms,max_rss_kib,checksum'
  for i in {0..6}; do
    order='dbde6aa 21ba68f'
    if ((i % 2 == 0)); then order='21ba68f dbde6aa'; fi
    for profile in shared created distinct; do
      for rev in $order; do
        row=$("$tmp/$rev/bench" "$profile")
        echo "$i,$profile,$rev,$row"
      done
    done
  done
)
```

# Everyday file browsing

[Paired results](results.md) · [Raw measurements](runs.json) · [Widget probe](../../../tests/workflow_benchmark.cpp)

This study compares the merged standard KDE build (`84950dd`) with the same renderer after the folder, thumbnail, search and network changes (`4bd6bc5`). Both builds use the Blood launcher and scan worker, Qt Widgets and the raster grid. The earlier [Dolphin comparison](../dolphin-0.1.0/results.md) is a separate study.

## How to reproduce it

Use a Linux checkout with both commits, the [source build dependencies](../../../INSTALL.md), Python 3.10 or newer, Pillow, Xvfb, xauth, dbus-run-session and about 1 GiB of free space. The network test additionally needs rclone, fusermount3 and access to `/dev/fuse`. Omit `--loopback` to skip that workload. Run from the repository root.

```sh
scripts/benchmark_workflows.sh 84950dd 4bd6bc5 --runs 6 --loopback > build/workflows.json
python3 scripts/benchmark_workflow_report.py build/workflows.json
```

Replace the second revision with `HEAD` to test a later commit. The script exports both revisions under `build/`, compiles the same test probe into their private Qt libraries and removes the temporary trees when it finishes. It alternates which build runs first. All test data is generated locally. The WebDAV service binds to loopback and serves only the generated share, read-only. The test uses no configured rclone remote.

The report refuses incomplete pairs, unequal grid workloads or invalid timings. Use `--guard` to require lower median times for local revisits, follow-up searches, repeat-launch image previews and the first rows on network revisits when included. The report also includes all first-use costs. `make check` verifies the published table against its raw samples without launching a benchmark or mounting a filesystem.

## What each timer measures

- **Startup** starts immediately before launching the executable and ends at a populated Details viewport paint with the 25,000-file listing complete. Each trial has a new application profile. The kernel page cache remains warm. Sub-millisecond results indicate internal application timings, with no guarantee of display refresh or compositor latency.
- **Revisit** opens a one-file folder, then navigates back to 25,000 files and waits for the complete sorted model. The test checks the final count. A cached result still incurs navigation, model reset and layout work.
- **Search** runs four different queries across 80 subfolders with 250 files each. Each query returns 80 files. The first query includes index construction. The next three are summarized by the median within each trial. Timing starts at Enter and stops at complete results, excluding filter typing and clearing. The isolated profiles disable Baloo to test the portable path.
- **Network** uses a fresh rclone FUSE mount of 2,000 files served by a local WebDAV server on every launch. The first visit and the return after navigating away are timed separately. First rows means that the model contains entries, which can include cached preview rows. Complete means the worker has finished and the model has all 2,000 items. Both builds benefit from rclone's own directory cache on return. This isolates some mount overhead and does not predict WAN, SSHFS or SMB speeds.
- **Image grid** opens a folder of 1,000 distinct synthetic 1920 × 1280 JPEGs in a 1280 × 800 window, switches to 192 px thumbnails and waits until the visible requests finish. A second process starts with clean settings and the preceding process's desktop cache. It opens the same folder. This tests reuse across launches.
- **Scrolling** schedules 180 moves of 24 pixels each at 60 Hz over three seconds. The probe waits for a viewport paint for each move and checks for failed decodes. CPU time covers the GUI process including decoder and cache threads. The 95th percentile measures dispatch to a Qt paint in each run, with the median of those percentiles shown. Deadline counts include delays relative to scheduled input.

The recorded run used CachyOS on an AMD Ryzen AI Max+ 395, Linux 7.4.0-6-cachyos, Qt 6.12.1, rclone 1.76.1 and a private 1600 × 900 Xvfb display. All non-grid rows in the report use fresh profiles. Separate rows show the two cache states for grid operations. The paired win counts help distinguish consistent differences from close or noisy timings.

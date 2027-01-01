# Filtering, navigation and Qt Quick layout

[Results and chart](results.md) · [Desktop](samples.csv) · [Memory](memory.csv) · [Qt Quick](quick.json) · [Media](rendering.json) · [Environment](environment.json)

This follow-up compares KDE builds against `91651ee` on the same CachyOS workstation as the [first study](../README.md). The desktop and memory tests used `f2921e9`. The Qt Quick and media tests used `ae4c49b`, which also shares column positions between rows and avoids drawing the background twice.

## Desktop results

All ten tasks reached the correct filenames and item count sooner at the median. Six cut latency by at least 30%. Filtering took **2.83 ms**, down from **4.90 ms**. Showing hidden files fell from 3.81 to 2.70 ms, a 29.2% reduction. The 100,000-file window used 27.06 MiB of proportional memory, down from 29.45 MiB. Startup stayed near 19 MiB.

The filter uses one bit per ASCII letter to rule out impossible matches. The index is capped at 256 KiB. Longer searches still check the full substring. When hidden files form one group, Qt can insert or remove those rows while keeping the rest of the view. Portiko also gives the scanner more space to write during startup when Linux permits it, and delays automatic Git checks by 24 ms so a second navigation can cancel them.

The first 12 rounds put small-folder launch about 19% behind the reference. A second set of 12 put it 10% ahead. The chart uses **all 24 rounds**, with one median per build across both sessions. The resulting 4.7% reduction is small relative to that variation. Both sessions produced ten matching pairs of warm-up screenshots, including the folder contents and item counts.

## Rendering

The Qt Quick window showed 10,000 files in **116 ms** on Vulkan, down from **189 ms**. OpenGL took 143 ms, down from 191 ms. No extra frames appeared in the one-second idle check on either backend. Software frame submission rose from 1.14 to 1.35 ms for that folder. That regression prompted a [separate check with opaque backgrounds](../compact/README.md) in the software renderer.

Eight of nine preview and grid workloads opened at least 30% sooner. The exception was OpenGL video at 21.4%. The automatic preview fell from 145 to 82 ms, but its CPU time fell only 1.3%. All three playback modes had zero median dropped frames for both builds. The uncached JPEG test used 2.3% more CPU, and the 95th percentile for OpenGL resize input to paint rose from 0.94 to 1.02 ms.

## Reproduction

Use the [same fixtures and commands](../README.md#reproduce). Run the desktop command twice with `--runs 12` and save the first CSV before the second run. Confirm both environment files match, then append the second CSV without its header, adding 12 to its round numbers. Set `runs` to 24 in the combined environment file. The two sessions occupy rounds 1–12 and 13–24. The other suites use five memory rounds, five Qt Quick rounds and three rendering rounds. Omit the separate `tails` command from the original study.

The machine was shared. Some low-priority compilation overlapped the Wayland trials. All timed binaries stayed fixed within each suite. Absolute launch times varied considerably between sessions, including for `91651ee` itself. Compare each candidate with its own paired reference.

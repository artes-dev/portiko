# <img src="assets/portiko/portiko.svg" alt="" width="38" height="38"> Portiko

**Portiko is a high-performance alternative to Dolphin for KDE Plasma and other Linux desktops.**

In [20 paired runs on CachyOS](#performance), Portiko took a median of **9.09 ms** to display filenames and the item count when entering a folder with 10,000 files. In the [earlier Dolphin comparison](docs/benchmarks/results.md), Portiko 0.1.0 displayed filenames sooner in all ten tasks. Both studies used a warm filesystem cache.

Review changes on your Git branch, listen to a recording, or rename a folder of photos by creation date. Portiko runs on Wayland and X11.

[Install](#install) · [Performance](#performance) · [Media previews](#media-previews) · [Batch rename](#batch-rename) · [Extensions](#extensions) · [User guide](docs/guide.md) · [Contributing](#contributing)

![Portiko in Graphite Dark showing the feature/contours Git branch, changed files and a syntax-highlighted TOML preview](docs/screenshots/graphite.png)

## Install

**[Download Portiko 0.2.1 for Linux](https://github.com/artes-dev/portiko/releases/tag/0.2.1)** · [Verify the OpenPGP signature](INSTALL.md#verify-a-download) · [Install](INSTALL.md#linux-packages)

- **x86-64** — Choose the Arch package for CachyOS or Arch, the DEB for Debian or Ubuntu, or the matching RPM for Fedora, openSUSE or Enterprise Linux 10. An AppImage and a per-user archive are also available.
- **ARM64** — Choose the `arm64.deb` for Debian or Ubuntu, or the `aarch64.AppImage` to run with bundled Qt.

You can try Portiko alongside your current file manager. [Read the 0.2.1 release notes](https://github.com/artes-dev/portiko/releases/tag/0.2.1) for changes and upgrade details.

### Install from an archive or source

If you have a [release archive](INSTALL.md#quick-start), extract it and open a terminal in that folder. To install from source, get the code with Git.

```sh
git clone https://github.com/artes-dev/portiko.git
cd portiko
```

Run the installer as your regular user.

```sh
./install.sh
~/.local/bin/portiko "$HOME"
```

You can now launch **Portiko** from your desktop's application menu.

- **Install missing system packages** with `./install.sh --install-deps` on CachyOS, Arch, Debian, Ubuntu or Fedora.
- **Source builds** may download the Blood compiler and locked Markdown dependencies. With dependencies installed, the current binary archive installs without network access.

See the [installation guide](INSTALL.md) for prerequisites, upgrades and how to make Portiko your default file manager.

## Explore a folder

| Task | How to do it |
| --- | --- |
| Find a file | Press **Ctrl+F** to filter names as you type. Press **Enter** to search subfolders and **Esc** to return. |
| Work in two folders | Open a tab with **Ctrl+T** or split the window with **F3**. Each pane has its own tabs and history. |
| Rename an item | Select it, then click its highlighted name or press **F2**. Press **Enter** to save or **Esc** to cancel. |
| Preview a file | Select it and press **Space**. The inspector shows images, PDF pages, rendered Markdown and highlighted source. You can also edit tags. |
| Preview audio or video | Press **F11**, select a file and click **Play** in the [Inspector](#media-previews). |
| Review a repository | Click the branch in the status bar or press **Ctrl+Shift+G** to see diffs, stage or unstage paths, and switch local branches in a clean working tree. |
| Browse photos | Press **Ctrl+2** for the grid. Hold **Ctrl** and scroll to resize thumbnails from 32 to 256 px. **Ctrl+1** returns to details. |
| Open a terminal | Press **F4** to start a terminal in the current folder. |

**Desktop integration.** On Plasma, KWin draws the title bar and window controls. Portiko follows the desktop’s colors, fonts, icons and widget style by default. Open **Configure Portiko…** from the main menu or press **Ctrl+,** to choose **Graphite Dark** or **Porcelain Light** under **Appearance**. The screenshots show these optional palettes.

Drag files onto a folder to move or copy them. To open a file in a different app, right-click it and choose **Open With…**. Press **F9** to toggle Places or **Ctrl+M** to show the menu bar.

![Porcelain Light showing twelve landscape prints and the selected image’s dimensions and color model](docs/screenshots/porcelain.png)

**Network folders and drives.** Press **Ctrl+L** and enter a KIO URL such as `sftp://user@host/` or `smb://server/share/`. Mount a drive from the sidebar or browse a share’s Trash separately from your local files. See [Places and drives](docs/guide.md#places-and-drives) for setup.

## Media previews

Press **F11** to open the Inspector. Select a recording and click **Play** or the cover image. Drag the timeline to hear a different section, adjust the volume, or mute playback. Selecting another file stops the current track. The next one opens paused.

![Portiko showing a FLAC recording paused at 45 seconds with embedded artwork, track tags, playback controls and audio details](docs/screenshots/audio.png)

- **Audio** shows embedded cover art, title, artist, album, date and genre when available, plus duration, codec, channels, sample rate and bit rate.
- **Video** uses the same controls. Click **Full screen** to expand the picture and press **Esc** to return.
- **Images** show the original dimensions and available camera settings, including lens, shutter speed and ISO.

In source builds after 0.2.1, **Configure Portiko → Inspector → GPU acceleration** lets you choose hardware video decoding, direct OpenGL rendering, or software playback. [See the rendering benchmarks](docs/benchmarks/rendering.md) for CPU time, preview latency and memory use.

Playback uses libmpv. ExifTool reads camera settings. See [media dependencies](INSTALL.md#requirements-and-storage) for your distribution.

## Batch rename

To number photos by file creation time, select the files and press **F2**. Choose **Number before extension** and **Creation date**, then click **Preview**. Portiko shows each proposed change, such as `Alpine.png` to `Alpine_1.png`. Check the list and click **Apply Rename**.

Press **Ctrl+Shift+R** with nothing selected to work on all visible files. Use **Ctrl+F** first to narrow the list. You can also add a prefix or suffix, replace text or convert names to lowercase.

Portiko refuses to overwrite files. Press **Ctrl+Z** in the same pane to review and undo the last batch. See [batch rename](docs/guide.md#batch-rename) for ordering and conflict handling.

## Extensions

Right-click a file to see commands that match your selection. **Archive Inspector** extracts individual entries into a new folder. **Duplicate Finder** lets you review matching files and select extra copies without deleting them.

| Archive Inspector | Duplicate Finder |
| --- | --- |
| ![Two postcards checked for extraction from a ZIP in Archive Inspector](docs/screenshots/archive-inspector.png) | ![Duplicate Finder with one extra copy selected in each of two groups](docs/screenshots/duplicate-finder.png) |

Portiko also includes **Image Tools** for resizing and converting images, **Git Companion** for comparing revisions, **Storage breakdown** for finding large files, and a **Markdown** renderer for the inspector.

Open **Extensions** with **Ctrl+Shift+E** to add, configure, disable or remove extensions. Commands run when you choose them, with your account's permissions. Install only code you trust.

[Write an extension](EXTENSIONS.md) in any language that can read stdin and write stdout. Add native menu items, request input, show a review list or render a preview.

## Performance

### Returning to folders and photos

In [six paired rounds](docs/benchmarks/workflows/README.md) comparing two standard KDE builds, Portiko restored a 25,000-file folder in **0.50 ms** and loaded the first 16 thumbnails on a repeat launch in **5.72 ms**. The table measures time until the application has the rows or images ready. Display refresh adds latency.

| Workload | Before | With caching |
| --- | ---: | ---: |
| Revisit 25,000 files | 14.68 ms | 0.50 ms |
| Repeat a filename search with a different term | 5.88 ms | 2.40 ms |
| Return to a WebDAV mount, first rows | 8.38 ms | 0.73 ms |
| Return to a WebDAV mount, full refresh | 8.39 ms | 7.44 ms |
| Open the photo grid on a repeat launch | 27.83 ms | 5.72 ms |

Building the index raised first-search time from 5.75 to 12.15 ms. With an empty thumbnail cache, the first page took 32.11 ms instead of 27.51 ms and scrolling used 34.4% more CPU time. On the repeat launch, scrolling used 70.1% less CPU time. The network test used a local WebDAV server via rclone. [All timings, including startup and scrolling](docs/benchmarks/workflows/results.md) · [Cache settings and search behavior](docs/guide.md#revisiting-folders-and-searching)

### Earlier KDE improvements

In [20 paired trials](docs/benchmarks/kde/stream/README.md), opening a folder with 10,000 visible files from an existing window took **9.09 ms**, down from **15.40 ms** on the earlier KDE build. Typing a letter into the focused filter showed 100 matches and their count in **2.79 ms**, down from **4.78 ms**. A [separate test](docs/benchmarks/kde/focus/README.md#ctrlf-and-first-key-in-ms) included the Ctrl+F shortcut.

Six of ten desktop tasks cut median time to display filenames and counts by at least 30%. Back improved 29.3%, showing hidden files improved 27.7%, and startup improved 4.9% with 100 files and 13.0% with 10,000.

![Median reduction in time to display filenames and counts across ten desktop tasks](docs/benchmarks/kde/stream/desktop.svg)

In [five paired thumbnail trials](docs/benchmarks/kde/stream/README.md#previews-and-thumbnails), the standard raster grid loaded visible thumbnails **37.2% sooner** in a folder of 81 distinct 4K test images. With independent copies of the same photo, it loaded them **73.0% sooner**.

**Memory use.** In [five paired runs](docs/benchmarks/kde/stream/README.md#memory-in-the-desktop-window), private memory with 100,000 files open fell **40.7%**, from 22.17 to 13.14 MiB. Proportional memory fell **32.9%**, from 27.32 to 18.32 MiB. The test uses empty files with equal-length names. Startup memory barely changed.

**Video previews.** In [five paired 4K trials](docs/benchmarks/kde/stream/results.md#video-playback-by-round), Automatic mode showed the first frame in **97 ms**, down from **146 ms**. Playing the full five-second clip used 21.0% less CPU time. Neither build dropped frames in that mode. With explicit OpenGL, median renderer drops rose from five to eight.

### Portiko 0.1.0 and Dolphin

In the original 10,000-file test, clearing a filter took a median of **3.5 ms** in Portiko and **104.1 ms** in Dolphin. Revealing 200 hidden files took **3.7 ms** and **26.2 ms**, respectively.

![Median time to display filenames in ten desktop tasks. Portiko was quicker in all ten, including showing hidden files and reversing the name sort.](docs/benchmarks/desktop.svg)

The published benchmark compares Portiko 0.1.0 with Dolphin on CachyOS. Each task ran 12 times per app in a 1280 × 800 details view under Xvfb with a warm filesystem cache. The chart measures when filenames appeared. The detailed results also track when the item count caught up.

In a [separate comparison of earlier Portiko builds](docs/benchmarks/comparison/results.md), median times fell **17.5% to 89.6%** across both measurements. Portiko now sorts the listing once and reuses it for filtering and toggling hidden files.

[Full results and timing ranges](docs/benchmarks/results.md) · [Method and reproduction steps](docs/guide.md#desktop-benchmarks) · [Raw timings (CSV)](docs/benchmarks/samples.csv)

## Contributing

Portiko uses [Blood](https://github.com/anomalyco/blood) for directory scans, search, Git operations and rename planning. The desktop interface uses C++20 and Qt 6.

Install the [build dependencies](INSTALL.md#requirements-and-storage), put Blood 0.0.28 on your `PATH` and run the following commands from a source checkout.

```sh
make -j2
./build/portiko .
make check
```

See the [test guide](docs/guide.md#verification) for desktop test dependencies and memory measurements. When changing behavior, include a test that demonstrates the change.

When [reporting a bug](https://github.com/artes-dev/portiko/issues), include your Portiko version (`portiko --version`), distribution, desktop, session type (Wayland or X11) and steps to reproduce the issue. Please remove private paths and filenames from screenshots.

## License

Portiko is licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). Third-party components retain their respective licenses.

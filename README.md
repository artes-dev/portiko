# <img src="assets/portiko/portiko.svg" alt="" width="38" height="38"> Portiko

**Portiko is a high-performance alternative to Dolphin for KDE Plasma and other Linux desktops.**

Portiko displayed filenames sooner in [all 10 tasks we benchmarked](#performance) on CachyOS with a warm filesystem cache. When opening a folder with 10,000 files, Portiko took a median of **15.8 ms** to show filenames, compared with **136.6 ms** for Dolphin.

Navigate with the keyboard, review changes on your current Git branch, preview a document or ask Portiko to number a folder of photos by creation date.

[Install](#install) · [Performance](#performance) · [File assistant](#file-assistant) · [Extensions](#extensions) · [User guide](docs/guide.md) · [Contributing](#contributing)

![Portiko in Graphite Dark showing the feature/tiles Git branch, changed files and a syntax-highlighted TOML preview](docs/screenshots/graphite.png)

## Install

**[Download Portiko 0.1.1 for Linux](https://github.com/artes-dev/portiko/releases/tag/0.1.1)** · [Verify the OpenPGP signature](INSTALL.md#verify-a-download) · [Install](INSTALL.md#linux-packages)

- **x86-64** — Choose the Arch package for CachyOS or Arch, the DEB for Debian or Ubuntu, or the matching RPM for Fedora, openSUSE or Enterprise Linux 10. An AppImage and a per-user archive are also available.
- **ARM64** — Choose the `arm64.deb` for Debian or Ubuntu, or the `aarch64.AppImage` to run with bundled Qt.

Portiko runs on Wayland and X11. You can try it alongside your current file manager. Native packages and the AppImage start offline on first use. To add the local model, press **Ctrl+,** and choose **File Assistant → On-device GGUF → Set up local AI**.

### Install from an archive or source

If you have a [release archive](INSTALL.md#quick-start), extract it and open a terminal in that folder. To install from source, get the code with Git.

```sh
git clone https://github.com/artes-dev/portiko.git
cd portiko
```

From either folder, run the installer as your regular user. A fresh install downloads **about 1.6 GB** for local AI. To skip that download, use `./install.sh --offline` in place of `./install.sh`.

```sh
./install.sh
~/.local/bin/portiko "$HOME"
```

You can now launch **Portiko** from your desktop's application menu.

- **Local AI** runs on the CPU. Setup includes llama.cpp and a quantized MiniCPM5-2B model. No GPU, account or API key is required.
- **Offline mode** includes folder summaries, searches, batch renames and the bundled extensions. To add local AI later, press **Ctrl+,** and choose **File Assistant**.
- **Install missing system packages** with `./install.sh --install-deps` on CachyOS, Arch, Debian, Ubuntu or Fedora. You can combine this flag with `--offline`.
- **Source builds** may download the Blood compiler and packages even with `--offline`. For a network-free install, use that flag with a compatible release archive and preinstalled system dependencies.

See the [installation guide](INSTALL.md) for prerequisites, upgrades, model setup and how to make Portiko your default file manager.

## Explore a folder

| Task | How to do it |
| --- | --- |
| Find a file | Press **Ctrl+F** to filter names as you type. Press **Enter** to search subfolders and **Esc** to return. |
| Work in two folders | Open a tab with **Ctrl+T** or split the window with **F3**. Each pane has its own tabs and history. |
| Rename an item | Select it, then click its highlighted name or press **F2**. Press **Enter** to save or **Esc** to cancel. |
| Preview a file | Select it and press **Space**. The inspector shows images, PDF pages, rendered Markdown and highlighted source. You can also edit tags. |
| Review a repository | Click the branch in the status bar or press **Ctrl+Shift+G** to see diffs, stage or unstage paths, and switch local branches in a clean working tree. |
| Browse photos | Press **Ctrl+2** for the grid. Hold **Ctrl** and scroll to resize thumbnails from 32 to 256 px. **Ctrl+1** returns to details. |
| Open a terminal | Press **F4** to start a terminal in the current folder. |

**Desktop integration in the source build.** On Plasma, KWin draws the title bar and window controls. Portiko follows the desktop’s colors, fonts, icons and widget style by default. Open **Configure Portiko…** from the main menu or press **Ctrl+,** to choose **Graphite Dark** or **Porcelain Light** under **Appearance**. The screenshots show these optional palettes.

Press **Ctrl+T** to open a second tab, **F3** to split the view, **F9** to toggle Places or **Ctrl+M** to switch between the toolbar menu and the menu bar.

![Porcelain Light showing a grid of twelve postcards, the selected image in the inspector and an offline answer counting the images](docs/screenshots/porcelain.png)

**New in the source build** — Press **Ctrl+L** to open a KIO URL such as `sftp://user@host/` or `smb://server/share/`. Mount a drive from the sidebar or browse a share's Trash separately from your local files. [Places and drives](docs/guide.md#places-and-drives) covers setup and supported locations. The 0.1.1 packages support local paths and already-mounted shares.

## File assistant

Press **Ctrl+K**, type a request and press **Enter**. Try these examples in **Offline** mode.

| Request | Result |
| --- | --- |
| `What is in the folder Inter?` | A summary such as “Inter contains 2 font files, 2 text files and a subfolder.” |
| `Show my 5 largest files` | Selects the five largest files, or all of them if there are fewer than five. |
| `Number files by creation date` | Previews names such as `Alpine_1.png` and `Fjord_2.png`, oldest first. |
| `Replace draft with final` | Shows the proposed filename changes before you apply them. |

For searches and renames, select files to limit the operation or clear the selection to use the visible list. Folder summaries count the folder's direct contents, even when a name filter is active.

**You review every batch rename.** Portiko checks for conflicts and refuses to overwrite existing files. If creation times are unavailable, try `Number files by modification date`. To undo the last batch, press **Ctrl+Z** in the same window's file view and review the original names.

For more flexible phrasing, [choose a provider](docs/guide.md#providers-and-privacy). Portiko supports the on-device model, a local OpenAI-compatible server or a cloud provider with your own key.

**What leaves your machine?** Common folder questions stay local in every mode. Before a cloud request, Portiko shows the destination and asks for confirmation. It sends your prompt, including anything you pasted, and task instructions. It never automatically attaches directory listings, paths or file contents.

## Extensions

Right-click a file to see commands that match your selection. **Archive Inspector** extracts individual entries into a new folder. **Duplicate Finder** lets you review matching files and select extra copies without deleting them.

| Archive Inspector | Duplicate Finder |
| --- | --- |
| ![Two postcards checked for extraction from a ZIP in Archive Inspector](docs/screenshots/archive-inspector.png) | ![Duplicate Finder with one extra copy selected in each of two groups](docs/screenshots/duplicate-finder.png) |

Portiko also includes **Image Tools** for resizing and converting images, **Git Companion** for comparing revisions, **Storage breakdown** for finding large files, and a **Markdown** renderer for the inspector.

Open **Extensions** with **Ctrl+Shift+E** to add, configure, disable or remove extensions. Commands run when you choose them, with your account's permissions. Install only code you trust.

[Write an extension](EXTENSIONS.md) in any language that can read stdin and write stdout. Add native menu items, request input, show a review list or render a preview.

## Performance

In the same 10,000-file folder, clearing a filter took a median of **3.5 ms** in Portiko and **104.1 ms** in Dolphin. Revealing 200 hidden files took **3.7 ms** and **26.2 ms**, respectively.

![Median time to display filenames in ten desktop tasks. Portiko was quicker in all ten, including showing hidden files and reversing the name sort.](docs/benchmarks/desktop.svg)

Each task ran 12 times per app in a 1280 × 800 details view under Xvfb with a warm filesystem cache. The chart measures when filenames appeared. The detailed results also track when the item count caught up.

In a [separate comparison with the previous Portiko build](docs/benchmarks/comparison/results.md), median times fell **17.5% to 89.6%** across both measurements. Portiko now sorts the listing once and reuses it for filtering and toggling hidden files.

[Full results and timing ranges](docs/benchmarks/results.md) · [Method and reproduction steps](docs/guide.md#desktop-benchmarks) · [Raw timings (CSV)](docs/benchmarks/samples.csv)

## Contributing

Portiko uses [Blood](https://github.com/anomalyco/blood) for directory scans, search, Git operations and rename planning. The desktop interface uses C++20 and Qt 6.

Install the [build dependencies](INSTALL.md#requirements-and-storage), put Blood 0.0.28 on your `PATH` and run the following commands from a source checkout.

```sh
make -j2
./build/portiko .
make check
```

See the [test guide](docs/guide.md#verification) for desktop test dependencies and optional model checks. When changing behavior, include a test that demonstrates the change.

When [reporting a bug](https://github.com/artes-dev/portiko/issues), include your Portiko version (`portiko --version`), distribution, desktop, session type (Wayland or X11) and steps to reproduce the issue. Please remove private paths and filenames from screenshots.

## License

Portiko is licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). Third-party components retain their respective licenses.

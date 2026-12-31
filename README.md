# <img src="assets/portiko/portiko.svg" width="36" height="36" alt=""> Portiko

Portiko is a keyboard-oriented file explorer for Linux. Open a folder, see the active Git branch, inspect a file with Space, or use Ctrl+K to describe a selection or a batch rename. The application runs on Qt 6 under Wayland or X11.

## Install and launch

Run `./install.sh` in a checkout or extracted release. Use `./install.sh --install-deps` on a fresh CachyOS, Arch, Fedora, Debian or Ubuntu system that needs OS packages. A new install downloads and verifies a CPU runtime and a small model (about 1.6 GB). No existing llama.cpp, model, GPU or API key is required. Launch `~/.local/bin/portiko` or use your desktop's application menu.

Use `./install.sh --offline` to skip AI setup. Offline commands remain available. A source build may still fetch the Blood compiler and packages. See [INSTALL.md](INSTALL.md) for prebuilt bundles, dependencies, upgrades and offline installation.

### Developer build

The first build fetches the Markdown package and its locked dependencies using Blood. The build uses Blood 0.0.28, Clang 16 or newer, GNU Make, pkg-config, a C++20 compiler and Qt 6 development files for Widgets, Network, Concurrent and SVG. Install the Wayland platform plugin on Wayland. Git, GNU coreutils and GIO provide repository operations, transfers and desktop Trash. A working terminal emulator enables F4. The GGUF and API providers are optional.

```sh
make -j2
./build/portiko .
make install
portiko ~/Downloads
```

The default install prefix is `~/.local`. The installer adds the `portiko` command, a desktop entry and the recessed arch icon in SVG and nine PNG sizes. Portiko keeps the original `bloodfile` command, `bloodfile.desktop` ID and storage paths so existing shortcuts, settings, extensions and local models keep working.

The executable, desktop library and bundled plugins live in `lib/bloodfile`. Set `PREFIX=/usr DESTDIR=/path/to/staging` for distro packaging. Rebuild against the target distro's Qt and glibc. For older CPUs use `BLOOD_CPU=generic make` in a clean checkout.

The installer preserves the existing folder association. To opt in, first record the current handler with `xdg-mime query default inode/directory`. Run `xdg-mime default bloodfile.desktop inode/directory` to switch and repeat the query to verify. To return to Dolphin run `xdg-mime default org.kde.dolphin.desktop inode/directory`. KDE's D-Bus FileManager1 service and application-specific “show in folder” commands are separate from this association.

## Everyday use

| Key | Action |
| --- | --- |
| Ctrl+L | Edit the path, including relative paths and ~/ |
| Ctrl+F | Filter loaded names. Press Enter to search below this directory. Esc exits search. |
| Alt+Left / Right / Up / Home | Go back, forward, to parent or home |
| Ctrl+T / W / Tab | Open, close or cycle tabs |
| Ctrl+1 / Ctrl+2 | Details or grid |
| Ctrl++ / Ctrl+- / Ctrl+wheel | Enlarge or shrink grid thumbnails |
| Ctrl+0 | Reset the grid to 96 px |
| Ctrl+D / Ctrl+H | Pin this path or show hidden files |
| Space or F11 | Inspect metadata, text or a supported image |
| Ctrl+Shift+N / F2 / Delete | Create a folder, rename one item or send selected items to Trash |
| Ctrl+C / X / V | Copy, cut, paste local files. Dropping file URLs copies them. |
| Ctrl+Shift+G | Git menu for the working tree |
| Ctrl+Shift+E | Manage extensions or run an action |
| Ctrl+M | Show or hide the menu bar |
| Ctrl+K | Ask about the current selection or visible files |
| Ctrl+Z | Review undo of the last batch rename while the file view has focus |
| F3 | Toggle split view |
| F4 / F5 | Terminal here or reload |
| Ctrl+Shift+P | Actions and shortcut reference |
| Ctrl+, | Settings |
| Shift+F10 | Context menu for the selection |
| Ctrl+Shift+C / Alt+Enter | Copy location or show properties |

### Grid thumbnails

Press **Ctrl+2** to see image previews. Use **−** and **+** in the status bar or click the pixel value to pick a size from 32 to 256 px. You can also hold Ctrl and scroll. Portiko remembers your size. Toggle previews from the size menu or **Settings → Appearance → Show image thumbnails in Grid**.

Visible images load in the background at their original aspect ratio. The grid uses a 48 MiB memory cache and writes no thumbnail files. It shows the first frame of animations. Supported formats depend on your Qt image plugins. Unreadable files, symlinks, files above 64 MiB (4 MiB for SVG), and images above 64 megapixels keep their file icons.

### Settings and context menus

**Graphite Dark** is the default. Choose **Porcelain Light** or **Follow system (KDE)** in **Settings → Appearance → Color theme**. System mode follows the Plasma window color in `kdeglobals` and falls back to Qt’s system color scheme. Saving updates the open window and both split panes. New windows use your saved choice.

Drag the empty title bar or the Portiko logo to move the window. Double-click to maximize or restore. The path segments open ancestor folders. Click the current folder or press **Ctrl+L** to type a path. The Git branch and grid zoom controls share the status bar with the item count and selection size.

Adjust row density, icon size, location bar, title, sort order and detail columns. The Git column appears inside a working tree. Created times are unavailable on some filesystems.

**Startup & tabs** opens Home, a custom folder or the previous window's tabs. Restoration is opt-in. Opening a specific path takes precedence. **Behavior** controls click navigation, confirmation prompts and the terminal executable. **Inspector** controls text previews and the maximum size for image previews.

### Inspector

Press **F11** to show the inspector. Select a single item to see its preview, location, size and timestamps. Hover over a date for its time. **Open** uses the default application and **Copy path** copies the full local path. The location button reveals the item in its folder.

- Source and configuration previews include line numbers and syntax highlighting for common formats such as TOML, JSON, Python, C++ and Blood. Text previews read up to 32 KiB. Markdown previews use the bundled extension.
- PDF previews use the local Poppler utilities. Use the arrows below the page to step through the document. Only the requested page is rendered. Selecting another file cancels the previous request.
- Use **+** beside **Tags** to add or edit comma-separated labels. Clear the field to remove them. Tags are stored on the file or folder in the Linux `user.xdg.tags` extended attribute. They can travel with a file when copying with metadata preservation. Filesystem support and write access are required.

Use **Word wrap** below the text preview to fit long lines to the inspector width. Clear it to scroll horizontally. The setting applies to plain text, Markdown previews and source, and persists across launches.

Right-click empty space to create, paste, change view or sorting and open a terminal. Right-click a folder to pin it, open a new tab or window, or paste inside. Right-click a file for Open with, copy and move, duplicate, symbolic links, rename, Trash and properties. Multiple files offer batch rename. Ark enables compression and extraction. KDE uses kioclient for single-item properties when available.

### Places and drives

Click **Trash** in Places or choose **Go → Trash** to review deleted items. Filter by name or original location, sort by deletion date or size, and press **F5** to refresh. **Restore** returns selected items to their original folders if those folders exist and the names are available.

Use **Empty Trash…** in the window or right-click the sidebar icon. The confirmation covers the entire listing, including items hidden by the filter. Emptying permanently deletes those items and their folder contents. Portiko reads the freedesktop Trash in your home data directory and on local block devices shown under Drives.

Right-click a place, pinned folder or drive to open it in a new tab, window or split view. The menu also offers Properties, Copy Location, Paste into Folder and a terminal. In split view, each side has its own tabs and history. The accent line marks the active pane. **F3** closes the right pane.

- **Hide** conceals one shortcut. **Hide Section** conceals the whole group. To restore either, right-click a heading or empty sidebar space, enable **Show All Entries**, then uncheck the hide option on the dimmed entry or heading. These preferences belong to Portiko. Hiding a drive leaves it mounted.
- Choose **Add Entry** on a section or empty space to add a pinned shortcut. Use **Edit** to change its label, path or icon. Removing a shortcut leaves the folder intact.
- Use the section menu to change icon sizes, refresh drives or unlock the sidebar for resizing.
- **Unmount** asks for confirmation. Portiko disables it for the root filesystem and shared block devices. Optical media can offer **Eject**. The Partition Manager action opens the installed KDE utility for a local device.

The drives list uses Linux mount information. Mounted rclone, NFS, SSHFS and CIFS folders appear alongside local devices. Use filesystem paths for remote folders. KIO-only URLs, mounting unmounted devices and remote trash browsing are outside this version. A failed Trash request never falls back to permanent deletion.

### Ask about files

Press **Ctrl+K**, type a question and press **Enter**. The reply appears above the prompt. Select the text or use **Copy reply**, and press **Esc** to dismiss it. Exit recursive search before asking.

- “What is in the folder Inter?” can return “Inter contains 2 font files, 2 text files and a subfolder.”
- “What's in this folder?” describes the current folder. “What's in the selected folder?” describes one selected subfolder.
- “How many fonts are in Inter?” counts font files across formats. “How many .ttf files are in Inter?” counts one extension.

Portiko reads the folder directly each time. It groups files by extension, counts subfolders and symbolic links separately, and skips their contents. **Ctrl+H** controls whether hidden items count. Folder questions cover the whole folder even when the quick filter is active. Use quotes around names with ambiguous wording, such as “What's in the folder 'The Archive'?”

For searches and batch edits, select files to restrict the operation, or clear the selection to include the entire filtered view. Searches select the matches and report how many were found.

- “Rename the files in this folder to include an integer suffix numbering them by creation date”
- “Show my 5 largest files”
- “Find .pdf”
- “Replace draft with final”
- “Prefix release-”

Numbering starts at 1 and inserts an underscore and integer before the last extension. Linux birth timestamps include nanoseconds. Equal timestamps sort by name. If the filesystem omits birth times, ask for modification order instead. Only regular files are eligible for batch edits.

Read the before/after table before confirming. A small model can misunderstand the request. Only structured operations pass into the Blood planner. It checks names, detects destination conflicts, records file identity and revalidates it before applying. Each rename uses Linux `RENAME_NOREPLACE`. A midway failure triggers best-effort rollback. Other processes can still race file operations. Batch edits and transfers are not crash-atomic. One level of rename undo is held in the current window until the next batch or exit.

### Providers and privacy

Choose the provider in **Settings → File assistant** or at the right of the prompt. To add a local model after installing offline, choose **On-device GGUF → Set up local AI**, then save.

| Provider | Requirements and data flow |
| --- | --- |
| Offline | A built-in parser handles the example phrases. No network or weights. |
| On-device GGUF | Use the managed runtime and model or select your own compatible files. Portiko starts a CPU process on loopback with a random key on first use. It retires the process after five idle minutes. |
| Local API | Use a loopback OpenAI-compatible chat completions URL and model ID, for example a running Ollama server. A local proxy may have its own forwarding policy. |
| Cloud | Supply the HTTPS chat completions URL, a compatible model ID supporting JSON mode and a key in Settings or BLOODFILE_API_KEY. A prompt confirmation shows the endpoint host. The key is session-only. BLOODFILE_CA_FILE optionally supplies a trusted absolute PEM bundle for private HTTPS deployments. |

Common folder questions are answered locally in every mode, without starting a model or contacting a provider. For other phrasing the configured model can identify the question and its target. Portiko computes the answer locally.

The inference request contains the typed text, protocol instructions, model identifier and generation parameters. It excludes automatic directory listings, paths and file contents. Anything pasted into the prompt is part of the request. Model output is treated as data. Opening a file, terminal or plugin is a separate user action.

### Git

The branch badge shows the current branch and the count of changed entries at this level. The Git column marks untracked files with ??, modifications with M, staged-only changes with a leading + and nested changes with ••. Open the badge to inspect the log, working diff or staged diff, stage or unstage selected paths, or switch local branches in a clean worktree. Staging a directory includes its children. Diff output is capped at 16 MiB. The app uses the local Git client and repository settings. Use trusted checkouts.

### Extensions

Click **Extensions** in the sidebar, use the right-click menu or press **Ctrl+Shift+E**. Search by name, type, origin or file suffix. Select an extension to view its installed path, enable or disable it, and change its configuration. In split view, actions use the active pane.

- **Add extension** accepts a local program or an action or inspector JSON manifest. Choose the JSON file to install its menu commands. Only install code you trust. Extensions run with your account permissions.
- **Configure** changes which file types an inspector handles, or which selection an action receives and how long it can run. **Defaults** resets the draft. **Save** applies it.
- **Remove** moves a user extension to the Trash and clears its settings. Bundled extensions stay installed and can be disabled.

Commands can appear alongside built-in items in the right-click menu, **New**, the **…** Actions menu and the optional menu bar. Press **Ctrl+M** or choose **… → Show menu bar**. Portiko remembers this setting. Select the extension in **Extensions → Configure** to control its menu visibility. Existing single-program actions can opt in here too.

See [EXTENSIONS.md](EXTENSIONS.md#native-menu-commands) for runnable examples, protocol details and packaging.

#### Bundled tools

Right-click a matching file, use **…**, or enable the **Tools** menu with **Ctrl+M**. Commands run immediately when selected. Commands with options run when you submit the form. These four extensions work locally without a model or cloud service.

| Extension | How to use it |
| --- | --- |
| Image Tools | Select JPEG, PNG or WebP images to resize by longest edge, convert format, compress to WebP or strip metadata. Convert also accepts static BMP, GIF and TIFF. The commands write new sibling files with unique names. |
| Duplicate Finder | Choose **Find duplicate files…** on empty space to compare visible files. Select one file to find its matches or several to compare just those files. Review the checked copies, then click **Select checked files**. This only selects files. |
| Git Companion | In a Git working tree, view history or compare two revisions. Select paths to narrow the results. Right-click committed files to copy GitHub links pinned to the current commit. |
| Archive Inspector | Select one ZIP or TAR archive and choose **Inspect archive…**. Filter the file list, check the entries you want, and choose **Extract selected**. A new folder beside the archive preserves the internal paths. |

Image Tools uses Pillow 9.1+ with WebP support. It supports still images up to 40 megapixels and 128 MiB each. Resizing keeps the aspect ratio and never enlarges an image. Metadata stripping re-encodes the copy. Review copies before removing originals.

Duplicate Finder compares sizes before streaming SHA-256 over candidates. It skips symbolic links, counts hard-linked aliases once and leaves one file per group unchecked. With a single file selected it keeps that file unchecked. Otherwise it prefers the oldest creation timestamp, then the shortest name and alphabetical order. A recursive search can include nested files in the view. Review is limited to 10,000 rows.

Git Companion shows up to 100 commits. Revision comparison defaults to `HEAD~1` and `HEAD`. Permalinks require a GitHub.com `origin` or `upstream` and refer to committed content. An unpushed commit may be unavailable on GitHub.

Archive Inspector supports ZIP-family files and TAR variants supported by Python, including gzip, bzip2 and xz. It skips links, duplicate paths, unsafe names and encrypted ZIP entries. Limits are 10,000 entries, 2 GiB expanded TAR and 512 MiB per extraction. The filter leaves previous checks intact. Check the count before extracting. If a job is forcibly stopped, inspect the output folder for partial results.

#### Markdown inspector

Select a Markdown file and press **Space** or **F11** if the inspector is hidden. Use **Preview** and **Source** to switch between formatted text and the original markup. The **Extensions → Markdown → Enabled** checkbox controls automatic previews across launches.

The bundled [Blood extension](plugins/markdown/main.blood) renders GitHub-style Markdown, including tables, task lists and fenced code. It recognizes the suffixes in [its manifest](plugins/markdown/markdown.json) case-insensitively. MDX, R Markdown and Quarto are treated as text. Code and raw HTML are never executed. Links are inert and images appear as descriptions. The preview runs locally without an AI provider.

The inspector reads up to 128 KiB for these documents and indicates truncation. A failed or slow renderer falls back to source. Custom renderers start disabled and require approval before automatic previews. The view caps output at 1 MiB and cancels work after 2.5 seconds or on a new preview.

#### Menu actions

Right-click a file or folder and choose **Storage breakdown…**. For one folder the report covers its direct, non-hidden files. For a selection of files it groups them by type. Right-click empty space and choose **Select largest file** to highlight the largest non-hidden regular file in the current directory. The same commands are available from **Tools**.

To try a custom command, choose **Add extension** and select `plugins/digest.py.json` with `digest.py` next to it (Python 3.11+). **Calculate SHA-256…** appears when only regular files are selected. The manager also offers a command picker and **Run**.

Each menu action receives one UTF-8 JSON document on stdin. The selection contains relative names, including nested names in a recursive search.

```json
{"version":1,"directory":"/tmp/example","selection":["a.txt","b.txt"]}
```

By default, return plain text on stdout or exit nonzero with a diagnostic on stderr. A manifest can also route output to the selection, clipboard, status area, a review window or a folder refresh. The default action timeout is 30 seconds. Use the supplied directory instead of assuming a working directory.

## Implementation

The Blood executable owns the command entry point, directory enumeration, recursive search, metadata, Git protocol, file actions, offline intent parser, validation, batch planning, rollback and inventory. The native Qt 6 view is C++ and handles painting, interaction, desktop integration, network transport and model lifecycle. A small C bridge loads the view only for desktop launches and provides Linux no-replace rename. Worker processes never initialize Qt.

Directory workers use a directory descriptor, statx and a reused buffer. The binary stream allows a partial first view while scanning continues. File data is rendered through a shared model, with icons and date strings generated on demand. New navigation cancels old work. Recursive search matches UTF-8 names with ASCII case folding, skips symlink traversal and stops at 50,000 hits. Blood's directory iterator skips non-UTF-8 names.

## Verification

`make check` runs Blood check, lint and unit tests, Python worker tests and a desktop test under Xvfb. The desktop checks require Qt 6 Test, xdotool, xauth, xvfb-run and a working Qt xcb platform plugin. The tests use disposable folders and isolated XDG settings. GIO's trash test needs a checkout on a filesystem with Trash support.

```sh
BF_TEST_MODEL=/path/to/model.gguf BF_TEST_SERVER=/path/to/llama-server bash tests/ui.sh
BF_TEST_TLS=1 bash tests/ui.sh
BF_BENCH_DIR="$HOME/.cache" scripts/benchmark.sh 100 10000
```

The TLS test uses a temporary HTTPS endpoint, a dummy credential and OpenSSL. The benchmark additionally needs Dolphin, dbus-run-session, Python Xlib and Pillow. It launches fresh processes in alternating order after one warmup per application and size. For each process it polls the rendered final count label every 2 ms on an isolated 96 DPI X display. Inspect the two reference screenshots under `build/` when changing fonts or desktop versions. The status-label coordinates are specific to the test layouts.

### Local benchmark

CachyOS on x86-64, Qt 6.12.1, Dolphin 26.12.0, Btrfs, warm cache, seven launches per application per size. Portiko used its default details view and Dolphin used its default icon view. Fixtures contained empty text files.

| Files | Portiko median | Dolphin median |
| ---: | ---: | ---: |
| 100 | 193.7 ms | 359.7 ms |
| 10,000 | 124.8 ms | 286.9 ms |

These measurements cover launch through display of the final file count. Launch times varied across the two runs for both applications, so compare the applications within each row. Cold disks, in-process navigation, remote mounts, thumbnail completion and file transfer throughput were outside the test.

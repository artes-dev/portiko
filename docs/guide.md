# Portiko user guide

[Overview](../README.md) · [Installation](../INSTALL.md) · [Shortcuts](#shortcuts) · [Inspector](#inspector) · [Places and drives](#places-and-drives) · [Git](#git) · [Extensions](#extensions) · [Benchmark](#desktop-benchmarks)

## Shortcuts

| Key | Action |
| --- | --- |
| Ctrl+L | Enter a folder path, relative path, ~/ or KIO URL |
| Ctrl+F | Filter loaded names. Press Enter to search below this directory. Esc exits search. |
| Alt+Left / Right / Up / Home | Go back, forward, to parent or home |
| Ctrl+T / Ctrl+W | Open or close a tab |
| Ctrl+Tab / Ctrl+Shift+Tab | Next or previous tab |
| Ctrl+Page Down / Ctrl+Page Up | Next or previous tab |
| Ctrl+Q | Quit the current window |
| Ctrl+1 / Ctrl+2 | Details or grid |
| Ctrl++ / Ctrl+- / Ctrl+wheel | Enlarge or shrink grid thumbnails |
| Ctrl+0 | Reset the grid to 96 px |
| Ctrl+D / Ctrl+H | Pin this path or show hidden files |
| Space or F11 | Inspect metadata, text or a supported image |
| Ctrl+Shift+N / F2 / Delete | Create a folder, rename one item or send selected items to Trash |
| Ctrl+C / Ctrl+X / Ctrl+V | Copy, cut or paste files. |
| Ctrl+Shift+G | Git menu for the working tree |
| Ctrl+Shift+E | Manage extensions or run an action |
| Ctrl+M | Show or hide the menu bar |
| F3 | Toggle split view |
| F4 / F5 | Terminal here or reload |
| F9 | Show or hide Places |
| Ctrl+Shift+P | Open the main menu, including extension commands and Keyboard Shortcuts |
| Ctrl+, | Configure Portiko |
| Shift+F10 | Context menu for the selection |
| Ctrl+Shift+C / Alt+Enter | Copy location or show properties |

## Revisiting folders and searching

Back, Forward and tab switches can restore a local folder immediately. Portiko shares up to 12 recent listings across its panes and limits their storage to 8 MiB. A listing expires after one minute. Linux filesystem notifications invalidate it sooner when a name, file or permission changes. If Portiko cannot watch the folder, it reads it again. **F5** always requests a fresh listing.

Use **Ctrl+F** to filter the current view, then **Enter** to find matching filenames in subfolders. **Esc** returns to the folder. Search matches part of a filename and ignores ASCII case. It follows the hidden-files setting and skips traversal through directory symlinks. A search can return up to 50,000 items.

- If KDE Baloo is enabled and `baloosearch6` is available, simple searches can show verified matches while the full search runs. The final listing includes files outside Baloo's database. Portiko leaves the system indexing settings alone.
- During the first local search, the Blood worker collects filenames as it walks the tree. Later queries in the same pane can reuse them for up to two minutes and read current metadata for matching files. Leaving the folder, changing hidden-file visibility or receiving filesystem events invalidates the index.
- The index stays in memory. If it exceeds 2,048 watched folders or 4 MiB of encoded names, if a folder is inaccessible, or if the system runs out of watches, Portiko finishes the search without saving the index. Searching a network location uses the regular worker.

## Drag and drop

In Details or Grid, drag files or folders onto a folder. Release when the destination is highlighted and choose **Move Here**, **Copy Here** or **Cancel**. In split view (**F3**), drop on empty space in the other pane to use its current folder.

Hold **Ctrl** as you release to copy or **Shift** to move without opening the menu. Shift-drops respect the move confirmation setting in **Configure Portiko → Behavior**. Dropping local files from a separate window or another application copies them.

## Rename in place

In details or grid view, click a filename to select it. Once the item is highlighted, pause and click the name again to edit it in place. With one item selected, press **F2** or choose **Rename** from the right-click menu to edit it immediately.

For files, Portiko selects the name before the final extension. It selects the full name for folders and names such as `.env`. Press **Ctrl+A** to include the extension. **Enter** or moving focus away saves the edit. **Esc** cancels it.

Double-click the name to open the item. If you use single-click opening, click the icon or elsewhere on the row to open it. To rename a recursive search result, open its containing folder first.

## Grid thumbnails

Press **Ctrl+2** to see image previews. Use **−** and **+** in the status bar or click the pixel value to pick a size from 32 to 256 px. You can also hold Ctrl and scroll. Portiko remembers your size. Toggle previews from the size menu or **Configure Portiko → Appearance → Show image thumbnails in Grid**.

Visible images load in the background at their original aspect ratio. The grid sizes its in-memory cache to the viewport and display scale, with up to 4 MiB extra for scrolling. Switching to details or changing folders clears that memory cache. Portiko shows the first frame of animations. Supported formats depend on your Qt image plugins. Unreadable files, symlinks, files above 64 MiB (4 MiB for SVG), and images above 64 megapixels keep their file icons.

By default, local grid previews also use the [freedesktop thumbnail cache](https://specifications.freedesktop.org/thumbnail/latest-single/). The desktop can reuse these PNGs after Portiko exits. Each thumbnail includes the source URI and modification time. Portiko checks that it can still open the original before using a cached image. It skips this disk cache for KIO and detected network or FUSE mounts.

To keep new previews in memory only, turn off **Configure Portiko → Appearance → Use the desktop thumbnail cache for local images**. This leaves existing files in `$XDG_CACHE_HOME/thumbnails` (usually `~/.cache/thumbnails`) alone because other applications share that directory.

The standard desktop grid can reuse a decoded thumbnail for hard links and identical copies. When neighboring PNG or JPEG files have the same size and are at most 512 KiB, Portiko can compare their contents. It keeps at most one encoded image per grid for that comparison. It only shares the thumbnail when every byte, the image format and the requested thumbnail size match.

## Settings and context menus

On KDE Plasma, KWin draws the window frame. Move, resize, tile and maximize Portiko with the same title bar, buttons and shortcuts you use in other KDE apps. Other desktops use the standard Qt window for their platform.

Open the **Main Menu** at the end of the toolbar and choose **Configure Portiko…** or press **Ctrl+,**. Under **Appearance → Color theme**, **Follow system (KDE)** is the default. It follows your desktop palette, including changes while Portiko is open. **Graphite Dark** and **Porcelain Light** override the application colors. Your window manager still controls the title bar. Existing theme selections are preserved.

Click a path segment to visit an ancestor or press **Ctrl+L** to enter a location. The tab bar appears when you open a second tab and disappears when only one remains. In split view, each pane has its own tabs. The window title, Places and the shared menu bar follow the active pane.

When space is tight, Portiko hides secondary toolbar buttons and collapses Places to leave room for filenames. Use **F9** to show Places again. **View** in the main menu provides the view modes, panels and sorting options. The status bar shows the item count, selection size, Git branch and grid zoom controls when available.

Adjust row density, icon size, location bar, title, sort order and detail columns. The Git column appears inside a working tree. Created times are unavailable on some filesystems.

**Startup and Tabs** opens Home, a custom folder or the previous window's tabs. Restoration is opt-in. Opening a specific path takes precedence. **Behavior** controls click navigation, confirmation prompts and the terminal executable. **Inspector** controls text previews and the maximum size for image previews.

Right-click empty space to create, paste, change view or sorting and open a terminal. Right-click a folder to pin it, open a new tab or window, or paste inside. Right-click a file to copy, move, duplicate, create a symbolic link, rename, move to Trash or view properties. Ark enables compression and extraction. KDE uses kioclient for single-item properties when available.

To open a file with a different app, right-click it and select **Open With…**. On Plasma, the desktop’s **Choose Application** window lists suggested apps. Use **Show All Installed Applications** for more choices. **Open** still uses your default app.

## Inspector

Press **F11** to show the inspector. Select a single item to see its preview, location, size and timestamps. Hover over a date for its time. **Open** uses the default application and **Copy Path** copies the local path or KIO URL. The location button reveals the item in its folder.

- **Audio and video** open paused. Click **Play**, the cover or the video frame to start or pause playback. Click or drag the timeline to seek. Use the speaker and volume slider for sound. Selecting another file or hiding the Inspector stops playback. For video, **Full screen** expands the player and **Esc** returns to the Inspector.
- **Audio** previews include MP3, FLAC, WAV, Ogg, Opus, AAC and M4A, subject to the installed codecs. Embedded cover art and track tags appear when present. Press **Play** to see an oscilloscope trace of the current audio below the artwork or in place of the music icon. Pause freezes the trace and seeking moves it to the new playback position. The trace uses the local FFmpeg command when available. The audio details include duration, bit rate, codec, channel layout and sample rate when available.
- The video details include dimensions, duration, codec, frame rate, average bit rate and audio information. The Inspector also shows the embedded title and media creation date when available. Playback uses the local libmpv installation. Supported codecs depend on your distribution.
- **Images** show the original pixel dimensions, accounting for rotation, even when the preview is scaled down. Portiko also shows megapixels, color information and transparency when available. With ExifTool installed, photos can include the capture date, camera, lens, focal length, aperture, shutter speed and ISO. The Inspector does not request GPS coordinates.
- Source and configuration previews include line numbers and syntax highlighting for common formats such as TOML, JSON, Python, C++ and Blood. Text previews read up to 32 KiB. Markdown previews use the bundled extension.
- PDF previews use the local Poppler utilities. Use the arrows below the page to step through the document. Only the requested page is rendered. Selecting another file cancels the previous request.
- Use **+** beside **Tags** to add or edit comma-separated labels. Clear the field to remove them. Tags are stored on the file or folder in the Linux `user.xdg.tags` extended attribute. They can travel with a file when copying with metadata preservation. Filesystem support and write access are required.

Use **Word wrap** below the text preview to fit long lines to the inspector width. Clear it to scroll horizontally. The setting applies to plain text, Markdown previews and source, and persists across launches.

### GPU acceleration

Open **Configure Portiko → Inspector → GPU acceleration**. Changing this setting reloads the active preview. The Inspector shows **Hardware decoder** when libmpv reports one.

| Mode | What changes |
| --- | --- |
| Automatic (video decoding) | The default. libmpv tries a compatible hardware decoder and copies frames back for the regular Qt preview. Unsupported codecs use software decoding. Automatic also stays on the CPU if the Linux [memory pressure metric](https://docs.kernel.org/accounting/psi.html) for full stalls averages at least 10% over ten seconds when the preview opens. This is a Portiko heuristic. |
| OpenGL video | libmpv renders into a Qt OpenGL framebuffer. Compatible drivers can keep decoded frames on the GPU. With limited driver or Qt support, libmpv can copy frames or decode in software. |
| OpenGL video, photos and grid | Also uses OpenGL to scale the Inspector photo and draw the grid. Qt can reuse textures while an image is cached. Large grids and higher display scales can use more memory. |
| Off | Uses software video decoding and regular Qt painting. |

During video playback in Automatic and Off modes, a worker prepares the next frame while the window can still display the previous one. Portiko limits the spare image to 8 MiB. Larger outputs use the original single image buffer. When available, mpv starts with one scaling thread and can restore automatic threading if conversion takes too long. The [playback tests](benchmarks/kde/video/README.md) cover CPU time, memory, dropped frames and time spent painting.

File scanning, sorting and filtering stay on the CPU. The thumbnail workers ask Qt to decode JPEGs at reduced resolution. Audio previews and embedded album art use the regular player. Portiko requests an OpenGL surface only for a selected preview or active grid in an OpenGL mode. The driver or Qt can retain memory after the surface closes.

To recover from a driver problem or compare paths without changing settings, start a new process with `PORTIKO_GPU=off portiko`. The other values are `auto`, `video` and `on`, in the order shown above. An unavailable OpenGL context falls back to the regular Qt view. Offscreen testing uses software.

See the [rendering measurements and reproduction steps](benchmarks/rendering.md) before choosing a mode.

## Places and drives

Open **Places → Recent Files** or **Go → Recent Files** to see local files grouped by **Today**, **Yesterday** and earlier dates. The most recently opened files come first. Collapse a date with its arrow, filter by name or path, or press **F5** to refresh. Right-click a file and choose **Open Containing Folder** to select it in its original folder.

Portiko combines its own opens with available desktop history, including the current Plasma activity. It shows up to 200 files from the last 90 days, skipping missing files and network mounts. **Remove from Recent Files** hides selected entries. Right-click **Recent Files** in Places and choose **Clear Recent Files…** to clear the list for Portiko. Both actions leave the files and other applications’ history intact. To stop recording and displaying recent files, turn off **Remember and show recently opened files** under **Configure Portiko → Behavior**.

**Devices** lists mounted data volumes by filesystem label, including internal disks mounted at custom paths such as `/data`. For an unlabeled volume, Portiko uses the desktop’s suggested name, partition name, disk model or mount folder. If a volume has several mount points, click its name to open the main one or right-click it and choose **Mount Points** to pick another. Portiko prefers the filesystem root, then the shortest path by directory depth.

The bar under each mounted drive shows how much space is used. The label shows available space and total capacity. Mounted shares under **Remote** also show a bar when the server reports capacity. Unmounted devices show their size when available. Portiko leaves them unmounted until you choose to connect.

Click **Trash** in Places or choose **Go → Trash** to review deleted items. Filter by name or original location, sort by deletion date or size, and press **F5** to refresh. **Restore** returns selected items to their original folders if those folders exist and the names are available.

Use **Empty Trash…** in the window or right-click the sidebar icon. The confirmation covers the entire listing, including items hidden by the filter. Emptying permanently deletes those items and their folder contents. Portiko reads the freedesktop Trash in your home data directory and on local block devices shown under **Devices**.

Right-click a place, pinned folder or drive to open it in a new tab, window or split view. The menu also offers Properties, Copy Location, Paste into Folder and a terminal. In split view, each side has its own tabs and history. The accent line marks the active pane. **F3** closes the right pane.

- **Hide** conceals one shortcut. **Hide Section** conceals the whole group. To restore either, right-click a heading or empty sidebar space, enable **Show All Entries**, then uncheck the hide option on the dimmed entry or heading. These preferences belong to Portiko. Hiding a drive leaves it mounted.
- Choose **Add Entry** on a section or empty space to add a pinned shortcut. Use **Edit** to change its label, path or icon. Removing a shortcut leaves the folder intact.
- Use the section menu to change icon sizes, refresh drives or unlock the sidebar for resizing.
- **Unmount** asks for confirmation. Portiko disables it for the root filesystem and shared block devices. Optical media can offer **Eject**. The Partition Manager action opens the installed KDE utility for a local device.

### Network folders and KIO

Portiko supports KIO, drive mounting and remote Trash. See [optional desktop services](../INSTALL.md#optional-desktop-services) for dependencies. Existing rclone, NFS, SSHFS and CIFS mounts continue to work by path.

**Remote → Network** opens the network browser. You can also choose **Go → Network** or enter `network:/` in the location bar. The browser shows mounted locations and saved shares first. While the page is open, Portiko asks KDE to list advertised SMB servers and their visible shares. With Avahi it also reads local service announcements for SMB, SFTP, WebDAV, FTP, NFS and AFP. Availability depends on the installed desktop workers and server permissions. Discovery does not mount anything.

- Filter the results by name, type or address. **F5** repeats discovery and **Esc** stops it.
- Select a share and choose **Open** to browse. If an SMB server requires authentication, select it and choose **Sign In…** or open it normally. Enter your username and password in KDE’s authentication dialog. Only select **Remember password** if you want KDE to save it. Discovery itself runs without login prompts.
- A server can advertise its name even if its SMB service is unreachable. When a local SMB server cannot be reached, Portiko checks the local Tailscale client, if installed, for one online device with the same hostname. **Try Tailscale** shows the alternate address before you connect. Check that it belongs to your server. The alternate connection starts at the server root without passing on your local address’s login. Use **Cancel** to stay on the original address or **F5** to try again.
- Select **Mount** to request a local path through KIO Fuse without leaving Network. After mounting, **Copy Path** copies the local path for use in other applications. The share appears in **Remote** for this window. Use **Pin to Sidebar** to keep the address for later. Mounting does not change system startup settings.
- Choose **Connect to Server…** to enter a known address, including shares that are not advertised. **KDE Locations** opens KDE’s other network shortcuts. On narrow windows you can find it in the right-click menu.

**Remote** updates automatically when you mount or unmount a share. It also shows visible network bookmarks from KDE Places, including SMB, SFTP and WebDAV folders saved in Dolphin. Adding, renaming or removing a bookmark in Dolphin updates open Portiko windows. Pin a share in Portiko to move it to **Pinned**. Unpin it to return it to **Remote**.

Portiko reads KDE Places locally and connects when you open a bookmark, mount it or paste into it. **Hide** affects only Portiko. To change the shared bookmark, edit it in Dolphin.

If an SMB bookmark in KDE Places already includes a password, Portiko passes it directly to KIO Fuse when connecting to that share or a folder inside it. The server, port and username must match. Portiko keeps the password out of the sidebar, copied addresses, history and error messages. It leaves the original KDE bookmark unchanged.

To copy from Downloads to a Windows share, select files or folders and press **Ctrl+C**. Right-click the share under **Remote** and choose **Paste into Folder** to stay in Downloads. You can also open the share and press **Ctrl+V** or right-click empty space and choose **Paste**. Right-clicking a file offers **Paste Here**, which targets the folder containing that file.

Portiko highlights the copied items in the open destination. Copies to SMB mounts and KIO Fuse use the destination’s rules for permissions and timestamps. A name conflict stops the copy without replacing the existing item.

For a mounted share, Portiko requests a small first batch before fetching more metadata in parallel. When you return within 30 seconds, you may see the previous results with **Refreshing…** while Portiko reads the share again. Portiko always checks the server on a revisit, subject to the mount's own caching. Press **F5** for a fresh listing if a change on another computer hasn't appeared. On mounted paths the automatic Git check waits for the listing to finish.

To specify a server, press **Ctrl+L** or choose **Go → Connect to Server…**. The same locations work from a terminal.

```sh
portiko 'sftp://user@host/home/user/'
portiko 'smb://server/share/'
portiko 'webdavs://server.example.org/documents/'
portiko 'zip:/home/user/Downloads/example.zip/'
```

For new connections, let KDE prompt for credentials. Portiko rejects passwords in addresses you enter. Bookmarks and restored tabs save the URL, so avoid putting tokens in it. Use **Ctrl+D** to pin the folder. **Esc** stops waiting for a connection and **F5** retries or refreshes it.

**Copy Location** copies the KIO URL. If you open a URL that points to a file through KIO Fuse, Portiko opens the parent folder and selects the file. Press **Enter** to open it.

KIO Fuse exposes a filesystem path to Portiko's file tools and [extension actions](../EXTENSIONS.md#discovery-and-protocol-v1). Available operations depend on the server and the installed KIO worker. Portiko skips Git probing for KIO URLs.

Without KIO Fuse, Portiko can use `kioclient` to browse a network folder and paste files into it. The status bar shows **KIO · Network folder**. For full editing support, install [KIO Fuse and the protocol worker](../INSTALL.md#optional-desktop-services), then press **F5** to reconnect. Virtual folders such as ZIP and TAR archives still show **KIO · Read-only browsing**.

### Mount a drive

Click a filesystem marked **Mount** under **Devices** to mount it and open the folder. Right-click for **Mount** without navigating, **Open in New Tab** or **Open in Split View**. UDisks2 handles authorization. Plugging in a device only refreshes the list. To rescan, right-click the Devices heading and choose **Refresh Devices**. Unlock encrypted volumes through the desktop first.

### Browse remote Trash

Right-click a mounted network drive and choose **Browse Remote Trash…**. Alternatively, open the root of a share or a remote home folder via KIO, click **Trash** and choose that location from the selector. Double-click a trashed folder to browse its contents. Use **Alt+Up** to go back. Right-click **Trash → Browse KDE Trash** to browse `trash:/` in the file view.

Portiko reads freedesktop Trash directories (`.Trash-$UID`, `.Trash/$UID` and `.local/share/Trash`) on the selected share. The server must expose those directories and permit access. Provider-specific recycle bins outside the filesystem are not included. Remote listings are read-only. **Restore** and **Empty Trash** act only on Local Trash. A failed Trash request never falls back to permanent deletion.

## Git

The branch badge shows the current branch and the count of changed entries at this level. The Git column marks untracked files with `??`, modifications with `M`, staged-only changes with a leading `+` and nested changes with `••`. Open the badge to inspect the log, working diff or staged diff, stage or unstage selected paths, or switch local branches in a clean worktree. Staging a directory includes its children. Diff output is capped at 16 MiB. The app uses the local Git client and repository settings. Use trusted checkouts.

## Extensions

Choose **Main Menu → Extensions…**, **Tools → Extensions…** in the menu bar, or press **Ctrl+Shift+E**. Search by name, type, origin or file suffix. Select an extension to view its installed path, enable or disable it, and change its configuration. In split view, actions use the active pane.

- **Add extension** accepts a local program or an action or inspector JSON manifest. Choose the JSON file to install its menu commands. Only install code you trust. Extensions run with your account permissions.
- **Configure** changes which file types an inspector handles, or which selection an action receives and how long it can run. **Defaults** resets the draft. **Save** applies it.
- **Remove** moves a user extension to the Trash and clears its settings. Bundled extensions stay installed and can be disabled.

Commands can appear alongside built-in items in the right-click menu, **New**, the **Main Menu** and the optional menu bar. Press **Ctrl+M** or choose **Main Menu → Show Menu Bar**. Portiko remembers this setting. Select the extension in **Extensions → Configure** to control its menu visibility. Existing single-program actions can opt in here too.

See the [extension development guide](../EXTENSIONS.md#native-menu-commands) for runnable examples, protocol details and packaging.

### Bundled tools

Right-click a matching file, open the **Main Menu**, or enable the **Tools** menu with **Ctrl+M**. Commands run immediately when selected. Commands with options run when you submit the form. These four extensions run locally.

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

### Markdown inspector

Select a Markdown file and press **Space** or **F11** if the inspector is hidden. Use **Preview** and **Source** to switch between formatted text and the original markup. The **Extensions → Markdown → Enabled** checkbox controls automatic previews across launches.

The bundled [Blood extension](../EXTENSIONS.md#develop-and-ship-a-blood-renderer) renders GitHub-style Markdown, including tables, task lists and fenced code. It recognizes the suffixes in its manifest case-insensitively. MDX, R Markdown and Quarto are treated as text. Code and raw HTML are never executed. Links are inert and images appear as descriptions.

The inspector reads up to 128 KiB for these documents and indicates truncation. A failed or slow renderer falls back to source. Custom renderers start disabled and require approval before automatic previews. The view caps output at 1 MiB and cancels work after 2.5 seconds or on a new preview.

### Menu actions

Right-click a file or folder and choose **Storage breakdown…**. For one folder the report covers its direct, non-hidden files. For a selection of files it groups them by type. Right-click empty space and choose **Select largest file** to highlight the largest non-hidden regular file in the current directory. The same commands are available from **Tools**.

To try a custom command, choose **Add extension** and select `plugins/digest.py.json` with `digest.py` next to it (Python 3.11+). **Calculate SHA-256…** appears when only regular files are selected. The manager also offers a command picker and **Run**.

Each menu action receives one UTF-8 JSON document on stdin. The selection contains relative names, including nested names in a recursive search.

```json
{"version":1,"directory":"/tmp/example","selection":["a.txt","b.txt"]}
```

By default, return plain text on stdout or exit nonzero with a diagnostic on stderr. A manifest can also route output to the selection, clipboard, status area, a review window or a folder refresh. The default action timeout is 30 seconds. Use the supplied directory instead of assuming a working directory.

## Implementation

The Blood executable owns the command entry point, directory enumeration, recursive search, metadata, Git protocol, file actions, validation and inventory. The native Qt 6 view is C++ and handles painting, interaction and desktop integration. A small C bridge loads the view only for desktop launches and provides Linux no-replace rename. Worker processes never initialize Qt.

On Linux the [Blood scanner](benchmarks/kde/stream/README.md) reads ordinary listings in 16 KiB chunks. It passes the names directly to `statx` using the open folder descriptor and sends the first 256 entries before finishing a large scan. Up to eight workers fetch metadata in parallel. A single writer preserves directory order, and a slow scan can show an early preview. Both views share one listing. Portiko packs filenames into a single string, shares sort indices for unfiltered results and generates icons and date strings on demand. New navigation cancels old work. Recursive search matches UTF-8 names with ASCII case folding, skips symlink traversal and stops at 50,000 hits. Blood's directory iterator skips non-UTF-8 names.

## Building from source

The [installation guide](../INSTALL.md#requirements-and-storage) lists the toolchain and system packages. With Blood 0.0.28 on your `PATH`, run `make -j2` in a source checkout. The first build fetches the locked dependencies for the Markdown renderer. Run `./build/portiko .` to open the checkout without installing anything.

Use `make install` to install the compiled app. The prefix defaults to `~/.local`. Use `BLOOD_CPU=generic make` in a clean checkout for older CPUs, or see [Building a release](../INSTALL.md#building-a-release) for the portable CPU build and packaging commands.

## Verification

`make check` runs Blood check, lint and unit tests, Python worker tests and a desktop test under Xvfb. The desktop checks require Qt 6 Test, dbus-run-session, xdotool, xauth, xvfb-run and a working Qt xcb platform plugin. Install FFmpeg to run the playback checks, which generate temporary audio and video files locally. The tests use disposable folders and isolated XDG settings. A private D-Bus session simulates KIO and UDisks2 so the mount tests do not touch real drives. GIO's trash test needs a checkout on a filesystem with Trash support.

### Measure memory use

Run `python3 scripts/memory.py build/bloodfile` for five fresh windows on a private 1440 × 960 Xvfb display. To compare builds, supply two executable paths, each beside its own `libbloodfile-qt.so` and plugins. The script alternates launch order and uses a fresh profile for each window. Allow space for 100,000 empty files and 512 copies of the 256 px application icon in the temporary directory.

The script samples `/proc/<pid>/smaps_rollup` after one second of settling at each step. PSS counts private pages and a proportional share of shared pages. USS counts private pages only. RSS counts all resident pages at full size. The medians describe the desktop process between jobs. They exclude peak memory during scanning and decoding, child processes and display server memory.

See the [latest desktop memory measurements](benchmarks/kde/panels/README.md#memory) for the current test. The historical table below shows median PSS from five runs per build on CachyOS with Qt 6.12.1. Both builds used the KDE interface, 1× scale and the Fusion style. The previous build used its default profile with no model running.

These runs used 38 Page Down presses in the image grid. The current script moves down 38 rows from the first image so the distance stays consistent across window layouts. If `xsel` is installed, the script checks that the selection reached `0114.png` on the private display.

| Window state | Previous (`2b9b8cb`) | Current (`5833b71`) |
| --- | ---: | ---: |
| Empty folder at startup | 16.85 MiB | 16.03 MiB |
| Details view with 100,000 files | 32.12 MiB | 26.27 MiB |
| Empty folder after the large folder | 26.80 MiB | 16.11 MiB |
| Grid after 38 Page Down presses at 256 px | 56.53 MiB | 24.55 MiB |
| Same image folder in details view | 56.54 MiB | 21.66 MiB |
| Empty folder after the image folder | 56.54 MiB | 21.71 MiB |

Shared libraries, theme, scale, window size and image contents affect these numbers. The largest change comes from sizing the thumbnail cache to the window and discarding it when you leave grid view.

## Desktop benchmarks

The [workflow comparison](benchmarks/workflows/README.md) covers fresh launches, revisits, repeat searches, a 1,000-image grid, sustained scrolling and a local WebDAV server mounted with rclone. It includes steps to compare two commits with generated files.

[Chart](benchmarks/desktop.svg) · [Medians and ranges](benchmarks/results.md) · [Raw timings](benchmarks/samples.csv) · [Environment](benchmarks/environment.json)

### What the chart measures

The README reports the median time until the requested filenames appear in a running desktop window. The clock starts just before process creation for launches, or just before sending the final key or mouse click for other tasks. Each app gets one untimed pass through each sequence, then 20 measured passes. Portiko goes first in odd rounds and Dolphin in even rounds. Every measured round is included.

The recorded run compared Portiko 0.3.0 and Dolphin 26.12.0 on CachyOS with an AMD Ryzen AI Max+ 395, Btrfs and Qt 6.12.1. Both apps ran in **1280 × 800 details view**, sorted by name with previews off, on the same 96 DPI Xvfb display. Each used its own row layout, sorting implementation and sidebar. Dolphin used its full-width status bar.

The test uses an isolated home directory, XDG settings and D-Bus session. It excludes the Plasma compositor and monitor latency. The isolated session logged unavailable PipeWire and systemd user services. A full Plasma session may behave differently.

The test captures a settled reference window for each step. It polls for an exact pixel match over roughly four filenames, normally rows 2 through 5, with a 1 ms sleep between attempts. Dolphin sometimes leaves a 15 px gap above its header. The harness looked for the same filename pixels within 18 px vertically in Dolphin, less than one row. It kept the count and Portiko probes fixed. The CSV records two elapsed times for each task.

- **`names_ms`** is the first match with the reference filenames. This is the chart metric. It measures what you can see and does not require every off-screen item to finish loading.
- **`ready_ms`** is the first poll where both the filenames and the final item count match. An app can update its status bar later than the list. Reversing the sort keeps the count unchanged.

The chart calculates time saved from unrounded medians. For each task the percentage is 100 × (Dolphin − Portiko) / Dolphin. The [tables](benchmarks/results.md) also show the middle 50% of measurements and how often Portiko finished first in paired rounds. Sub-millisecond differences are below the intended precision of this test.

### Workload

All files contain 1 KiB of text. The test creates them in a reproducible shuffled order, reads their metadata and leaves the filesystem cache warm. The small folder has 100 files. The large folder has 10,000 visible files and 200 hidden files. Exactly 100 of the visible names contain `z`.

Each round uses two fresh processes per app.

1. **Launch and navigate.** Launch into the small folder. Type the large folder's path in the location bar and time from **Enter**. Go back with **Alt+Left**, then forward with **Alt+Right**.
2. **Launch and change the view.** Launch into the large folder. Focus the filename filter with **Ctrl+F** in Portiko or **Ctrl+I** in Dolphin. Time typing `z`, then clearing it with **Backspace**. Close the filter, toggle hidden files on and off with **Ctrl+H**, then click **Name** to reverse the order. Filtering works on the current folder only.

This is a local, warm-cache comparison on one CachyOS machine. It doesn't measure cold disk reads, file transfers, recursive search, network mounts, thumbnail generation or performance under Wayland. Results can change with hardware, desktop services, fonts and application versions.

### Memory with the folder open

The [memory table](benchmarks/results.md#memory-after-opening-a-folder) uses separate launches so reading memory cannot affect latency. Six paired rounds use the same small and large folders as the timing test, plus a third folder of 100,000 visible 1 KiB files with equal-length names. Each app goes first in three rounds. Portiko and Dolphin each run alone in the test display, with one untimed calibration per folder size.

For each fresh process, the harness waits until the reference filenames and item count are visible, waits one second, checks for remaining child processes and reads `/proc/PID/smaps_rollup`. It rechecks the displayed rows and count before accepting the sample. The results cover the main window process, excluding desktop services and temporary scan workers. They describe settled usage. Peak usage during scanning can be higher.

- **Proportional memory (PSS)** apportions shared pages among the processes using them.
- **Private memory (USS)** adds the process's private clean and dirty pages.
- **Resident memory (RSS)** counts shared pages in full. Other running applications and loaded libraries can affect all three figures.

[Raw memory samples](benchmarks/memory.json) · [Earlier Portiko 0.1.0 and Dolphin timings](benchmarks/dolphin-0.1.0/results.md)

### Reproduce the comparison

From a source checkout, install the [build dependencies](../INSTALL.md#requirements-and-storage), Blood, Dolphin, the Breeze Light color scheme, Xvfb, xauth, xdotool, `dbus-run-session`, `findmnt`, Python 3.10+, Python Xlib and Pillow. Choose a writable directory on the filesystem you want to measure.

```sh
BF_BENCH_DIR="$HOME/.cache" scripts/benchmark.sh 100 10000 --runs 20
BF_BENCH_DIR="$HOME/.cache" scripts/benchmark.sh 100 10000 --runs 6 --memory
python3 scripts/benchmark_report.py build/benchmark
```

Review the PNG references in `build/benchmark/` before interpreting the results. They can show local mount names. Check that each action produced the expected files, count and view. If fonts or application layouts differ, adjust `PROBES` and the name header coordinates in `scripts/benchmark.py`. A timeout stops the run and saves a diagnostic screenshot.

The report generator validates the paired observations, includes memory results if `memory.json` is present and writes `desktop.svg` and `results.md` next to the CSV and environment metadata. To rebuild the published chart from the recorded data alone, run `python3 scripts/benchmark_report.py docs/benchmarks`.

### Compare two Portiko builds

The [before-and-after results](benchmarks/comparison/results.md) come from a separate run. Both builds used the same files, screen probes, keyboard events and alternating order. The benchmark checked that their final item counts matched for every task. Each build has its own reference filenames because the old view could jump to the last screen of matches when a filter was applied. The new view starts at the first match when filtering from the top without a selection.

The report measures the reduction in median time as `100 × (previous − new) / previous`. It applies the threshold to unrounded medians for both milestones on all ten tasks. Individual runs can overlap, particularly on the shortest tasks where the polling interval is a substantial fraction of the measurement.

To compare your current checkout with the build used for the previous chart, run the following commands from the repository root. This comparison uses two Portiko builds and doesn't require Dolphin.

```sh
git worktree add --detach build/control 62c25c2
make -C build/control -j2 all
scripts/benchmark.sh 100 10000 --runs 12 --baseline build/control
python3 scripts/benchmark_report.py build/benchmark/comparison
python3 scripts/benchmark_report.py --check --min-reduction 10 build/benchmark/comparison
```

The comparison directory contains its own [samples](benchmarks/comparison/samples.csv) and [environment](benchmarks/comparison/environment.json), including both Git revisions. The Dolphin chart and its samples stay separate.

### What changed

- Portiko scans each folder on navigation. It starts the scan while updating the address bar and reuses breadcrumb buttons when the layout stays the same. When traveling through history, it gives a fast scan up to 1 ms to finish before painting an empty list.
- On flat listings of at least 4,096 entries, the Blood worker sends the first 256 results before reading the remaining metadata in batches with up to four tasks. It preserves directory order and uses the same metadata and symlink rules as the serial path.
- The two views share a sorted list of row numbers. Filtering and toggling dotfiles reuse that order. A regular scan reads metadata for hidden entries too, which can cost more in folders with many hidden files. Recursive searches still skip hidden subtrees when hidden files are off. Press **F5** to force a fresh scan.
- The inspector initializes on first use. Portiko groups rapid view preference changes into one save so the next frame can appear before the settings file is flushed to disk.

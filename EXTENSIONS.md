# Writing Portiko extensions

Portiko supports two executable interfaces. Pick the one that matches when your code should run. Links to source files in this guide refer to the [Portiko repository](https://github.com/artes-dev/portiko). The release archive includes the runnable checksum example.

| Interface | Trigger | Input on stdin | Output on stdout |
| --- | --- | --- | --- |
| Menu action | The user chooses a command from a menu or clicks **Run** in **Extensions** | One versioned JSON document | Plain text or a declared native result |
| Inspector renderer | A user selects a matching file while previews are enabled | UTF-8 document text | An HTML fragment for the inspector |

Both interfaces launch a process directly with no arguments and close stdin after writing the input. Read until EOF. Use any language that supports standard streams. A script needs a working shebang. Keep logs out of stdout.

**Install only trusted code.** Extensions run with your user account's permissions, including access to files and the network. Portiko removes `BLOODFILE_API_KEY` from its environment. Other environment variables can reach extensions. The preview widget blocks external resources, but the extension process itself is unsandboxed. Never pass filenames or document contents to a shell.

## Manage local extensions

Open **Extensions** in Portiko or press **Ctrl+Shift+E**. **Add extension** accepts a Linux executable, a script starting with `#!`, or a JSON manifest for action commands or an inspector. Portiko creates a private executable copy without changing the source. Include any required interpreter or runtime in your installation instructions. Only the program is copied, so install dependencies separately.

Select an entry to see its source, copy its installed path, toggle **Enabled** or open **Configure**. Settings persist per extension. Use **Defaults** followed by **Save** to restore the original configuration. **Remove** moves a user program to the Trash and clears its configuration after confirmation. To upgrade a local extension, remove the old copy and install the updated program. Bundled extensions can be disabled and configured.

## Native menu commands

An action can add several commands to Portiko's own Qt menus. Each has a label, icon, placement, selection rule and result type. Portiko builds menus from metadata and the active pane's loaded file list. Choosing a command runs it immediately. If the command declares input fields, Portiko collects those values first. Opening a menu never starts an extension.

### Try a command

In **Extensions → Add extension**, choose [digest.py.json](plugins/digest.py.json) alongside [digest.py](plugins/digest.py). Select one or more regular files and right-click. **Calculate SHA-256…** also appears in the toolbar’s **Main Menu** and **Tools**. Press **Ctrl+M** to toggle the optional menu bar. Selecting a folder hides this command.

For your own extension, put these two files in the same directory and install `names.py.json`. The program name is always the manifest filename minus its final `.json`. A manifest cannot specify a different executable, shell command or arguments. Select two Markdown files to try **Copy filenames** from Edit and **Count Markdown files** from Tools.

`names.py.json`

```json
{
  "version": 1,
  "name": "Selection tools",
  "commands": [
    {
      "id": "copy",
      "label": "Copy filenames",
      "icon": "copy",
      "menus": ["context", "edit", "actions"],
      "when": "selection",
      "result": "clipboard"
    },
    {
      "id": "count",
      "label": "Count Markdown files",
      "icon": "file",
      "menus": ["context", "tools"],
      "when": "files",
      "extensions": ["md", "markdown"],
      "result": "status"
    }
  ]
}
```

`names.py`

```python
#!/usr/bin/env python3
import json
import sys
from pathlib import Path

req = json.load(sys.stdin)
if req.get("version") != 1:
    sys.exit("Unsupported protocol")
names = req["selection"]
if req["command"] == "copy":
    sys.stdout.write("\n".join(Path(name).name for name in names))
elif req["command"] == "count":
    print(f"Markdown files selected — {len(names)}")
else:
    sys.exit("Unknown command")
```

### Sidebar commands

Add `sidebar` to a command’s `menus` to show a launcher under **Remote**. Use `when: always` and `result: status`. Sidebar commands cannot require inputs, a repository, visible files or suffix filters. Sidebar clicks send an empty directory and selection along with the command ID and settings. A bundled action can set the top-level field `enabledByDefault` to `false` to require explicit activation. User preferences take precedence.

Cloud Drives uses this placement to start a separate manager window. Its launcher returns immediately so Google sign-in and the lifetime of each systemd user service are independent of the command timeout.

### Command fields

| Field | Contract |
| --- | --- |
| `id` | Required, unique within the extension. Start with an ASCII letter, then use letters, digits, hyphens or underscores. Maximum 64 characters. Portiko sends this exact value as `command` on stdin. |
| `label` | Required menu caption of up to 80 characters. Use plain text without tabs, control characters or shortcut hints. Ampersands are displayed literally. |
| `menus` | Required, nonempty array. Use `context` for right-click, `actions` for the **Main Menu** and **Ctrl+Shift+P**, `new` for the **New** button and **Create New** submenus, or `file`, `edit`, `view`, `go`, `tools` for the corresponding submenus and menu-bar entries. In split view the shared menu bar uses the active pane. |
| `icon` | Optional Portiko symbol name using the same syntax as an ID. Examples include `file`, `folder`, `copy`, `image`, `code`, `git`, `drive`, `terminal` and `archive`. Unknown names use the puzzle icon. See [the symbol catalog](native/style.hpp). |
| `when` | Optional. `always` is the default. Use `background` for an empty selection, `selection` for any nonempty selection, `file` or `folder` for exactly one, and `files` or `folders` for one or more of that kind. `files-or-background` accepts files or no selection. Links count only for general selections. |
| `extensions` | Optional array of lowercase suffixes without dots. Every selected item must be a regular file with one of these suffixes. Omit for folder and background commands. |
| `repository` | Optional boolean. Set to true to show this command only when Portiko detects a Git working tree. |
| `viewFiles` | Optional boolean. Set to true to request visible regular filenames at launch. **Folder only** disables this command. |
| `inputs` | Optional array of up to six fields in the command options dialog. See below. |
| `next` | Optional continuation command ID for `choices`. Must differ from the initial command ID. |
| `result` | Optional. Use one of the output modes below. |

A version-1 action manifest can declare 1–24 commands and must fit in 8 KiB. Supply an optional top-level `description` of up to 180 characters for the manager. The top-level `extensions` field is reserved for inspector manifests. When an extension declares at least three commands and several apply to the same menu, Portiko groups them in a submenu. **Configure** can hide menu commands while keeping the action available in the manager. **Folder only** blocks commands that need a selection. **Require a selection** blocks background commands.

### Native input fields

Use unique field IDs following the command ID rules. Portiko shows these fields when the user chooses the command. Submitting the form runs the action. Canceling leaves it unstarted. The example below shows the supported types.

```json
[
  {"id":"edge","label":"Maximum edge (px)","type":"integer","min":1,"max":16384,"default":1920},
  {"id":"format","label":"Format","type":"choice","options":["PNG","JPEG","WebP"],"default":"PNG"},
  {"id":"from","label":"From revision","type":"text","default":"HEAD~1"}
]
```

Integer bounds must be within ±1 billion and include the default. Choices need 1–32 options and a default from that list. Text defaults may be empty or use the label rules. Text entries can be up to 256 characters. The host sends the current values under `inputs` for that invocation. Validate values in the worker too. See [Image Tools](plugins/bundled/image-tools.py.json) and [Git Companion](plugins/bundled/git-companion.py.json).

### Native results

| Result | What to write to stdout on successful exit |
| --- | --- |
| `text` | UTF-8 plain text for the copyable results window. This is the default. |
| `status` | A short plain-text message for the status area. |
| `clipboard` | Exact UTF-8 clipboard content, including any trailing newline. Empty output preserves the clipboard. |
| `select` | A JSON array of relative filenames, e.g. `["one.txt","docs/two.md"]`. All names must be present in the current view. Empty or unmatched lists preserve the selection. Portiko discards results if the listing or selection changed during execution. |
| `refresh` | Portiko reloads the original pane if the listing is still current. An optional short message appears in the status area. |
| `choices` | A JSON object for a searchable checklist. With no `next`, the checked IDs select existing files in the original view. With `next`, the action button approves a second call to the same program. |

The [Storage breakdown manifest](plugins/Storage%20breakdown.json) and [Blood worker](inventory.blood) demonstrate both `text` and `select`. The worker can select the largest file without parsing a directory listing in the UI. Portiko validates results in the originating pane and never interprets stdout as shell commands or Qt markup.

The manager stores an installed action manifest with its preferences. To update a manifest, remove and reinstall the extension. Bundled actions ship their manifest next to the program. Manually copied executables and programs installed without a manifest retain their original request format. Under **Configure**, they can opt into the right-click, Actions and Tools menus.

### Review and continue

Return a title (up to 120 characters), optional summary (1,024), and up to 10,000 items. Each row requires a unique, nonempty string `id` and a display `label` (up to 4,096 characters each). `detail` (256) and `checked` (default false) are optional. Filtering preserves checks. An empty list displays the summary without a run button.

```json
{"title":"Duplicate Finder","summary":"Review matching files.","items":[
  {"id":"report.pdf","label":"report.pdf","detail":"Group 1"},
  {"id":"report (copy).pdf","label":"report (copy).pdf","detail":"Group 1","checked":true}
]}
```

The [Duplicate Finder worker](duplicates.blood) uses this form to select checked files without modifying them. For a continuation, also return an `action` button label such as `Extract selected`. Portiko passes the original request back to the same executable with `command` set to the manifest's `next` and `choices` set to the checked IDs. This call uses `refresh` and cannot chain another continuation. Changes to the active listing or selection invalidate pending choices. Verify IDs against the source again before writing, as in [Archive Inspector](plugins/bundled/archive-inspector.py).


## Menu actions

### Try a working action

Save this example as `selection.py`. It prints the relative names it receives without opening any files.

```python
#!/usr/bin/env python3
import json
import sys

request = json.load(sys.stdin)
if request.get("version") != 1:
    sys.exit("Unsupported Portiko protocol")
names = request["selection"]
print(f"{len(names)} selected in {request['directory']}")
for name in names:
    print(json.dumps(name, ensure_ascii=False))
```

Test the action in a terminal, then select `selection.py` in **Add extension**.

```sh
printf '%s' '{"version":1,"directory":"/tmp","selection":["one file.txt","src/hello.md"]}' | python3 selection.py
```

Alternatively, install the action manually under a display name of your choice.

```sh
actions="${XDG_CONFIG_HOME:-$HOME/.config}/Bloodfile/Bloodfile/plugins"
install -Dm755 selection.py "$actions/List selection"
```

Select a few files, choose the action in **Extensions** and click **Run**. **Refresh** discovers manual changes. **Open extensions folder** opens your user directory in a new tab.

### Discovery and protocol v1

Portiko scans the directory `plugins/` beside its actual executable first, then the user directory above. Each directly contained, visible, executable regular file becomes an action named after its filename. Symlinks and subdirectories are skipped. User actions require no manifest.

```json
{"version":1,"directory":"/home/me/project","selection":["README.md","notes/a b.md"]}
```

| Field | Meaning |
| --- | --- |
| `version` | Integer protocol version. Reject unsupported versions and ignore unknown fields. |
| `directory` | Absolute path of the active folder. Use this as the base for file operations. The process working directory is unspecified. |
| `selection` | Array of relative names. Recursive search can supply nested paths. An empty array denotes an empty selection or **Folder only** mode. Each extension defines its own empty-selection behavior. |
| `command` | Selected command ID for actions installed with a command manifest. Omitted for plain executable actions. |
| `inputs` | Optional object of values from the native input fields. |
| `viewFiles` | Array of visible regular filenames, relative to the directory, sent only when requested. Recursive search can include nested paths. |
| `choices` | Array of checked string IDs sent on the second call of a review action. |
| `settings` | Optional JSON object configured for this action. Omitted when empty. Validate values and supply defaults for missing keys. |

**Network folders.** When you open a [KIO URL](docs/guide.md#network-folders-and-kio) in the source build, an action receives the absolute path supplied by KIO Fuse in `directory`. The address bar still shows the URL. Resolve `selection` and `viewFiles` against the path from the current request. The mount can disappear or change between sessions, so avoid saving that path for later runs.

Portiko disables action commands in `trash:/` and in read-only virtual listings served by `kioclient`. On a mounted share, handle permission errors and disconnections even when the command is available.

**Configure** offers **Folder and selection**, **Require a selection** and **Folder only**. Requiring a selection disables **Run** when nothing is selected. All modes include the directory. A user-installed action can also take a JSON object such as `{"format":"short"}`. Read it with `request.get("settings", {})`. The host stores settings in plain text, so keep secrets out of this field.

Treat each name as data. Filenames may contain spaces, quotes, newlines, leading dashes or Unicode. Handle directories, symlinks, permissions and disappearing files deliberately. Extensions that write files must check for naming conflicts and handle failures themselves.

With the default text result, exit zero to display UTF-8 plain text. Empty output displays “No output”. A short stderr message on success appears in the status area. On failure, exit nonzero and describe the problem on stderr. Keep stdout within **4 MiB** and finish within the configured time limit of **1–30 seconds** (default 30). Exceeding these limits can terminate the process. There is no streaming results UI.

For a file-reading example see [digest.py](plugins/digest.py), which requires Python 3.11 or newer. The bundled [Storage breakdown](plugins/Storage%20breakdown) calls the [Blood inventory worker](inventory.blood) with the same JSON protocol.

## Inspector renderers

### Build a first preview

Create two files with the same stem in a development folder.

Save this manifest as `lines.json`.

```json
{"version":1,"name":"Line count","extensions":["lines"]}
```

Save this renderer as `lines`.

```python
#!/usr/bin/env python3
from html import escape
import sys

text = sys.stdin.buffer.read().decode("utf-8")
print(f"<h2>{len(text.splitlines())} lines in preview</h2>")
print(f"<pre>{escape(text)}</pre>")
```

Make the renderer executable, test it with markup-like input and open a sample folder.

```sh
chmod 755 lines
sample=$(mktemp -d)
printf 'alpha\n<b>literal</b>\n' > "$sample/example.lines"
./lines < "$sample/example.lines"
portiko "$sample"
```

Choose **Extensions → Add extension** and select `lines.json`. Portiko copies the neighboring program into the user extension directory under `inspectors/` and records its manifest and SHA-256 digest in your preferences. Choose **Line count → Enabled** and review the automatic preview permission. Close the window, select `example.lines` and press **F11** if the inspector is closed. The preview should show a two-line heading count and the literal text `<b>literal</b>`. Switch to **Source** to compare. **Settings → Inspector** controls all text previews.

User renderers start disabled. A program placed manually in the user inspector directory has no registration and cannot start automatically. Portiko checks a registered program against its recorded digest on a worker thread before rendering. A changed or missing program falls back to source. Remove and reinstall the extension after changing its code or manifest.

### Manifest and renderer contract

- Use a visible JSON file up to 8 KiB with integer `version` equal to `1`, a nonempty display `name`, and a list of lowercase suffixes without dots in `extensions`. The executable filename must match the manifest stem, with no `.json` suffix. Both must be regular files. Symlinks are ignored.
- Detection uses the lowercased suffix after the last dot. Users can override the manifest's list under **Configure**. The first enabled match wins, with bundled renderers checked first. Avoid overlapping suffixes. Images and PDFs use the built-in previews. Bundled renderers default to enabled and retain the `inspectors/<stem>` preference.
- The inspector reads a prefix of up to **128 KiB** from one regular file. It skips binary-looking input containing NUL bytes. The renderer receives the decoded UTF-8 text alone, with no path, JSON wrapper or truncation flag. The host indicates truncation in the UI. Do not assume the last line or code block is complete.
- Write a nonempty UTF-8 HTML fragment compatible with Qt's rich text renderer. Escape untrusted text, omit scripts and remote assets, and use headings, paragraphs, lists, tables, `pre` and `code` where appropriate. Leave colors to the theme. Links are inert. Resources such as local and remote images are blocked.
- Exit zero within **2.5 seconds** and return at most **1 MiB**. Failure, empty output, timeout or oversized output falls back to the original source. Selection changes can cancel work. Keep renderers read-only and safe to interrupt.

### Develop and ship a Blood renderer

The [Markdown extension](plugins/markdown/main.blood) is a standalone Blood package with a [manifest](plugins/markdown/markdown.json), package lock and tests. It reads stdin, renders GitHub-style Markdown and translates unsupported controls and images into text. To exercise it from a source checkout, run the following commands.

```sh
(cd plugins/markdown && blood check && blood lint && blood test)
make bundled
printf '# Sample\n\n**bold**\n' | build/plugins/inspectors/markdown
make check
```

For another bundled renderer, add build rules for both files to the `bundled` target in [Makefile](Makefile). Stage the executable as mode 755 and its manifest as mode 644 in [scripts/install-files.sh](scripts/install-files.sh). Include the package sources in [scripts/package.sh](scripts/package.sh) for release builds. At the default prefix the destination is `~/.local/lib/bloodfile/plugins/inspectors/`. The general user actions folder never enables automatic renderers.

Test both themes, malformed input, non-ASCII text, files larger than the preview limit, rapid selection changes and a failing process. See [discovery and installation](native/extensions.hpp), [the manager](native/extension_manager.hpp), [action execution](native/commands.hpp), [manager tests](tests/extension_checks.hpp) and [inspector tests](tests/inspector.cpp).

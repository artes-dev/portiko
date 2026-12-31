# Writing Portiko extensions

Portiko supports two executable interfaces. Pick the one that matches when your code should run.

| Interface | Trigger | Input on stdin | Output on stdout |
| --- | --- | --- | --- |
| Menu action | The user chooses an action in **Extensions** and confirms | One versioned JSON document | Plain text for a copyable results window |
| Inspector renderer | A user selects a matching file while previews are enabled | UTF-8 document text | An HTML fragment for the inspector |

Both interfaces launch a process directly with no arguments and close stdin after writing the input. Read until EOF. Use any language that supports standard streams. A script needs a working shebang. Keep logs out of stdout.

**Install only trusted code.** Extensions run with your user account's permissions, including access to files and the network. Portiko removes `BLOODFILE_API_KEY` from its environment. Other environment variables can reach extensions. The preview widget blocks external resources, but the extension process itself is unsandboxed. Never pass filenames or document contents to a shell.

## Manage local extensions

Open **Extensions** in Portiko or press **Ctrl+Shift+E**. **Add extension** accepts a Linux executable, a script starting with `#!`, or an inspector's JSON manifest. Portiko creates a private executable copy without changing the source. Include any required interpreter or runtime in your installation instructions. Only the program is copied, so install dependencies separately.

Select an entry to see its source, copy its installed path, toggle **Enabled** or open **Configure**. Settings persist per extension. Use **Defaults** followed by **Save** to restore the original configuration. **Remove** moves a user program to the Trash and clears its configuration after confirmation. To upgrade a local extension, remove the old copy and install the updated program. Bundled extensions can be disabled and configured.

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

Select a few files, choose the action in **Extensions**, click **Run**, check the executable path and confirm. **Refresh** discovers manual changes. **Open extensions folder** opens your user directory in a new tab.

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
| `settings` | Optional JSON object configured for this action. Omitted when empty. Validate values and supply defaults for missing keys. |

**Configure** offers **Folder and selection**, **Require a selection** and **Folder only**. Requiring a selection disables **Run** when nothing is selected. All modes include the directory. A user-installed action can also take a JSON object such as `{"format":"short"}`. Read it with `request.get("settings", {})`. The host stores settings in plain text, so keep secrets out of this field.

Treat each name as data. Filenames may contain spaces, quotes, newlines, leading dashes or Unicode. Handle directories, symlinks, permissions and disappearing files deliberately. Confirming the extension allows it to run. Portiko's batch review, collision checks and undo do not apply to extension writes.

Exit zero to display UTF-8 plain text. Empty output displays “No output”. A short stderr message on success appears in the status area. On failure, exit nonzero and describe the problem on stderr. Keep stdout within **4 MiB** and finish within the configured time limit of **1–30 seconds** (default 30). Exceeding these limits can terminate the process. There is no streaming results UI.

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

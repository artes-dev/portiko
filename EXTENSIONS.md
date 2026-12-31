# Writing Bloodfile extensions

Bloodfile supports two executable interfaces. Pick the one that matches when your code should run.

| Interface | Trigger | Input on stdin | Output on stdout |
| --- | --- | --- | --- |
| Menu action | The user chooses an action in **Extensions** and confirms | One versioned JSON document | Plain text for a copyable results window |
| Inspector renderer | A user selects a matching file while previews are enabled | UTF-8 document text | An HTML fragment for the inspector |

Both interfaces launch a process directly with no arguments and close stdin after writing the input. Read until EOF. Use any language that supports standard streams. A script needs an executable bit and a working shebang. Keep logs out of stdout.

**Install only trusted code.** Extensions run with your user account's permissions, including access to files and the network. Bloodfile removes `BLOODFILE_API_KEY` from its environment. Other environment variables can reach extensions. The preview widget blocks external resources, but the extension process itself is unsandboxed. Never pass filenames or document contents to a shell.

## Menu actions

### Try a working action

Save this example as `selection.py`. It prints the relative names it receives without opening any files.

```python
#!/usr/bin/env python3
import json
import sys

request = json.load(sys.stdin)
if request.get("version") != 1:
    sys.exit("Unsupported Bloodfile protocol")
names = request["selection"]
print(f"{len(names)} selected in {request['directory']}")
for name in names:
    print(json.dumps(name, ensure_ascii=False))
```

Test the action in a terminal and install it for the current user.

```sh
printf '%s' '{"version":1,"directory":"/tmp","selection":["one file.txt","src/hello.md"]}' | python3 selection.py
actions="${XDG_CONFIG_HOME:-$HOME/.config}/Bloodfile/Bloodfile/plugins"
install -Dm755 selection.py "$actions/List selection"
```

Select a few files, open **Extensions → List selection**, check the executable path, and confirm. Reopen **Extensions** after adding or removing a program. To find the exact user directory, choose **Open extensions folder**. Remove the executable or clear its execute permission to uninstall it.

### Discovery and protocol v1

Bloodfile scans the directory `plugins/` beside its actual executable first, then the user directory above. Each directly contained, visible, executable regular file becomes an action named after its filename. Symlinks and subdirectories are skipped. User actions require no manifest.

```json
{"version":1,"directory":"/home/me/project","selection":["README.md","notes/a b.md"]}
```

| Field | Meaning |
| --- | --- |
| `version` | Integer protocol version. Reject unsupported versions and ignore unknown fields. |
| `directory` | Absolute path of the active folder. Use this as the base for file operations. The process working directory is unspecified. |
| `selection` | Array of relative names. Recursive search can supply nested paths. An empty array means nothing is selected. Each extension defines its own empty-selection behavior. |

Treat each name as data. Filenames may contain spaces, quotes, newlines, leading dashes or Unicode. Handle directories, symlinks, permissions and disappearing files deliberately. Confirming the extension allows it to run. Bloodfile's batch review, collision checks and undo do not apply to extension writes.

Exit zero to display UTF-8 plain text. Empty output displays “No output”. A short stderr message on success appears in the status area. On failure, exit nonzero and describe the problem on stderr. Keep stdout within **4 MiB** and finish within **30 seconds**. Exceeding these limits can terminate the process. There is no streaming results UI.

For a file-reading example see [digest.py](plugins/digest.py), which requires Python 3.11 or newer. The bundled [Storage breakdown](plugins/Storage%20breakdown) calls the [Blood inventory worker](inventory.blood) with the same JSON protocol.

## Inspector renderers

### Build a first preview

Automatic previews only load from the application's `plugins/inspectors/` directory. Use a local development build so the example stays separate from your installed copy. Run `make` in a source checkout, then create two files in `build/plugins/inspectors/` with the same stem.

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
chmod 755 build/plugins/inspectors/lines
sample=$(mktemp -d)
printf 'alpha\n<b>literal</b>\n' > "$sample/example.lines"
build/plugins/inspectors/lines < "$sample/example.lines"
./build/bloodfile "$sample"
```

Select `example.lines` and press **F11** if the inspector is closed. The preview should show a two-line heading count and the literal text `<b>literal</b>`. Switch to **Source** to compare. Toggle **Extensions → Line count inspector** to test the fallback. **Settings → Inspector** controls all text previews. Restart Bloodfile to discover changed manifests.

### Manifest and renderer contract

- Use a visible JSON file up to 8 KiB with integer `version` equal to `1`, a nonempty display `name`, and a list of lowercase suffixes without dots in `extensions`. The executable filename must match the manifest stem, with no `.json` suffix. Both must be regular files. Symlinks are ignored.
- Detection uses the lowercased suffix after the last dot. The first enabled matching renderer wins. Avoid overlapping suffixes. The stem also identifies the saved on/off preference under `inspectors/<stem>`. New renderers start enabled.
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

Test both themes, malformed input, non-ASCII text, files larger than the preview limit, rapid selection changes and a failing process. The host implementations are in [inspector.hpp](native/inspector.hpp), [browser.hpp](native/browser.hpp) and [commands.hpp](native/commands.hpp). [Inspector tests](tests/inspector.cpp) exercise rendering, fallback, cancellation and the source toggle.

# Installing Portiko

From a source checkout or an extracted release archive, run this as your regular user.

```sh
./install.sh
~/.local/bin/portiko ~/Downloads
```

If your system is missing packages, run `./install.sh --install-deps` instead. This asks Pacman (CachyOS or Arch), APT (Debian or Ubuntu) or DNF (Fedora) to install the required packages before continuing. Only that package manager step uses sudo. Use an up-to-date distribution with glibc and Qt 6.

PDF inspection uses `pdfinfo` and `pdftoppm`. The `--install-deps` option installs Poppler (`poppler` on Arch and CachyOS, `poppler-utils` on Debian, Ubuntu and Fedora). Other file types remain available without these tools.

A fresh installation includes a CPU version of **llama.cpp** and **MiniCPM5-2B Q4_K_M**. Allow about 1.6 GB for the initial AI download. No GPU, API key, preinstalled model or background service is required. The server starts on loopback when you first ask a question. Press **Ctrl+K** and try “number files by creation date”. Review the proposed names before applying changes.

### Installation options

| Option | Effect |
| --- | --- |
| `--offline` | Skip AI downloads. A fresh install uses built-in offline commands. A source build may still download the compiler and locked Markdown packages. Use a release archive with installed OS dependencies for a network-free install. |
| `--local-ai` | Explicitly provision and select the managed local assistant, replacing any previous provider selection and GGUF paths. |
| `--prefix /absolute/path` | Choose the application location. The default is `~/.local`. User settings and model storage still follow XDG paths. |
| `--install-deps` | Ask the system package manager to install dependencies. |

Rerun the installer to upgrade. Without `--local-ai`, it preserves existing provider choices, including Offline and Cloud. To enable local inference later, open Settings, select **On-device GGUF**, click **Set up local AI** and save. You can also choose your own executable and compatible GGUF in that panel.

If a download fails, Portiko remains installed. Retry from Settings or run `./install.sh --local-ai` again. For diagnostics, `~/.local/lib/bloodfile/setup-ai --paths` provisions the files and prints the two paths without changing settings. A pre-existing model with a different checksum is left alone. Move it aside or select it manually if it is your own model.

The launcher appears as **Portiko**. Upgrading from Bloodfile keeps the `bloodfile` command as an alias, the `bloodfile.desktop` ID and the existing settings, model and plugin directories. No migration is required.

The installer leaves the default folder handler in place. To opt in, save the output of `xdg-mime query default inode/directory`, run `xdg-mime default bloodfile.desktop inode/directory` and query it again. To revert, use your original desktop ID in the same command.

### Requirements and storage

A release archive runs on a matching Linux architecture with compatible glibc, libstdc++, OpenMP and Qt 6 libraries (Widgets, Network, Concurrent, SVG and the appropriate Wayland or X11 platform plugin). Install Bash, Python 3, GNU coreutils, curl, CA certificates, tar, gzip, Git, GIO and xdg-utils. A source checkout additionally needs GNU Make, pkg-config, Clang 16 or newer, a C++20 compiler and Qt 6 development packages. The source installer finds Blood 0.0.28 or downloads a private copy.

The installer includes Image Tools, Duplicate Finder, Git Companion and Archive Inspector. Image Tools and its tests use Pillow 9.1+ with WebP support. The `--install-deps` option includes `python-pillow` on Arch and CachyOS, `python3-pil` on Debian and Ubuntu, or `python3-pillow` on Fedora. If Pillow is missing the installer warns you and leaves the other features available. All four tools work with `--offline`.

Install Ark for archive actions and a terminal emulator for the terminal shortcut. These desktop integrations are optional.

| Default path | Contents |
| --- | --- |
| `~/.local/lib/bloodfile/` | Application, desktop library, helper and bundled extensions |
| `~/.config/Bloodfile/Bloodfile.conf` | Settings under `XDG_CONFIG_HOME` |
| `~/.local/share/bloodfile/` | Versioned llama.cpp runtime and `models/MiniCPM5-2B-Q4_K_M.gguf` under `XDG_DATA_HOME` |
| `~/.cache/bloodfile/` | Private build compiler under `XDG_CACHE_HOME`, when needed |

The installer supports x86-64 and AArch64 release artifacts. The SHA-256 digests and filenames are pinned in `scripts/bootstrap.py` (or `build/bootstrap.py` in a release). Downloads come from [llama.cpp b10723](https://github.com/ggml-org/llama.cpp/releases/tag/b10723), [OpenBMB MiniCPM5-2B GGUF](https://huggingface.co/openbmb/MiniCPM5-2B-GGUF/tree/8ad02b786ab81e33d465e1c80562640c55ab2877) and [Blood v0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28). To supply these files locally, set `BLOODFILE_ARTIFACT_DIR` to an absolute directory containing the original files under their release filenames. The same checksums apply. Missing artifacts are downloaded when needed.

### Building a release

Run `make bundle` on your target distro to build generic-CPU binaries in a clean temporary directory. Distribute the matching tarball and checksum from `build/`. The archive contains the app, extensions and installer. The recipient needs no compiler. Qt and glibc come from the recipient's OS, so rebuild for incompatible distro versions.

```sh
make bundle
(cd build && sha256sum -c portiko-*.tar.gz.sha256)
bash tests/install.sh build/portiko-*.tar.gz
```

The archive test uses a disposable home and blocks network downloads. Set `BLOODFILE_ARTIFACT_DIR` to include the full local AI setup in the test. For distro packaging, `make install PREFIX=/usr DESTDIR=/absolute/staging/path` stages application files without downloading AI resources or writing user preferences.

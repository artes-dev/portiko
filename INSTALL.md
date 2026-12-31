# Installing Portiko

## Linux packages

Run `uname -m` to check your architecture. Choose **x86-64** for `x86_64` or **ARM64** for `aarch64`. Download a package from the [Portiko 0.1.1 release](https://github.com/artes-dev/portiko/releases/tag/0.1.1) into a fresh directory and verify it before installing.

### Verify a download

From the same release, download `portiko-release.asc`, `SHA256SUMS` and `SHA256SUMS.sig` alongside your package. With GnuPG installed, run the following in that directory.

```sh
gpg --show-keys --fingerprint portiko-release.asc
```

Check that there is exactly one primary key and its fingerprint matches the [Portiko release key](packaging/portiko-release.asc) you trust.

```text
EC8D 3B50 7F29 CA3F A9D4  AA05 27AB BC14 ED69 6E0F
```

Once it matches, verify the signed checksums and your file.

```sh
gpg --dearmor --output portiko-release.gpg portiko-release.asc &&
  gpgv --keyring ./portiko-release.gpg SHA256SUMS.sig SHA256SUMS &&
  sha256sum --check --ignore-missing SHA256SUMS
```

Proceed only if GnuPG reports a good signature and the **exact file you plan to install** reports `OK`. These commands leave your personal and system package keyrings unchanged.

Every package also has its own detached signature. To verify one directly, download its matching `.sig` file and run `gpgv --keyring ./portiko-release.gpg "$file.sig" "$file"` with `file` set to the package filename. The signatures are external to the packages, so tools such as Zypper can still report an unsigned RPM. On Arch, keep the detached signature outside the install directory unless you've configured pacman's trust for this key.

To check the release as a whole, download `RELEASE.asc` and run `gpgv --keyring ./portiko-release.gpg --output - RELEASE.asc`. The signed text records the tag, Git object, source commit and SHA-256 hashes. Signing was added to 0.1.1 after publication, preserving its original Git tag and downloads. Version 0.1.0 remains unsigned.

### x86-64

| Distribution | Run in the download directory |
| --- | --- |
| CachyOS and Arch Linux | `sudo pacman -U ./portiko-0.1.1-1-x86_64.pkg.tar.zst` |
| Debian 12 or 13, Ubuntu 24.04 or 26.04 and compatible derivatives | `sudo apt install ./portiko_0.1.1-1_amd64.deb` |
| Fedora | `sudo dnf install ./portiko-0.1.1-1.fedora.x86_64.rpm` |
| openSUSE Tumbleweed | `sudo zypper install --allow-unsigned-rpm ./portiko-0.1.1-1.suse.x86_64.rpm` |
| Enterprise Linux 10, including Rocky Linux 10 | `sudo dnf install ./portiko-0.1.1-1.el10.x86_64.rpm` |

### ARM64

On Debian 12 or 13, Ubuntu 24.04 or 26.04 and compatible derivatives, run `sudo apt install ./portiko_0.1.1-1_arm64.deb`. On other ARM64 Linux desktops, try the [AppImage](#appimage).

### Launch or remove a native package

Launch **Portiko** from the application menu or run `/usr/bin/portiko "$HOME"`. To remove it, uninstall `portiko` with the same package manager. Settings and models stay in your home directory. A previous user install in `~/.local` can take precedence over the system launcher. Check `command -v portiko` if an older version still opens.

### AppImage

On x86-64 or ARM64 Linux desktops with glibc 2.36 or newer, run `chmod +x "portiko-0.1.1-$(uname -m).AppImage"` once, then `"./portiko-0.1.1-$(uname -m).AppImage"`. If FUSE is unavailable, add `--appimage-extract-and-run` before the folder path. Delete the AppImage to remove it.

The AppImage includes Qt 6 and its Wayland and X11 plugins. It uses your desktop's graphics and font libraries, OpenMP, OpenSSL and external utilities listed under [requirements](#requirements-and-storage). On Enterprise Linux 10 and when using the AppImage, install Python Pillow 9.1+ with WebP support separately for Image Tools if needed.

The native packages and AppImage include the offline assistant and extensions. They do not download a model or change your default file manager. To install the optional CPU runtime and model for your user account, press **Ctrl+,**, choose **File Assistant → On-device GGUF → Set up local AI** and save.

## Quick start

The per-user archive is available for x86-64. Download the archive and its matching `.sha256` file, [verify the download](#verify-a-download), then check the archive and extract it in the download directory. For a source build on either architecture, skip this step.

```sh
sha256sum -c portiko-0.1.1-linux-x86_64.tar.gz.sha256 &&
  tar -xzf portiko-0.1.1-linux-x86_64.tar.gz &&
  cd portiko-0.1.1-linux-x86_64
```

From the checkout or extracted folder, run the installer as your regular user. To skip the 1.6 GB local AI download, use `./install.sh --offline`.

```sh
./install.sh
~/.local/bin/portiko "$HOME"
```

If your system is missing packages, run `./install.sh --install-deps` instead. This asks Pacman (CachyOS or Arch), APT (Debian or Ubuntu) or DNF (Fedora) to install the required packages before continuing. Only that package manager step uses sudo. Use an up-to-date distribution with glibc and Qt 6.

PDF inspection uses `pdfinfo` and `pdftoppm`. The `--install-deps` option installs Poppler (`poppler` on Arch and CachyOS, `poppler-utils` on Debian, Ubuntu and Fedora). Other file types remain available without these tools.

On a fresh install, `./install.sh` downloads a CPU version of **llama.cpp** and **MiniCPM5-2B Q4_K_M** by default. No GPU, API key, preinstalled model or background service is required. The server starts on loopback when a request first needs the model. [Common folder questions](docs/guide.md#ask-about-files) work without starting it. Press **Ctrl+K** and try “number files by creation date”. Review the proposed names before applying changes.

## Installation options

| Option | Effect |
| --- | --- |
| `--offline` | Skip AI downloads. A fresh install uses built-in offline commands. A source build may still download the compiler and locked Markdown packages. Use a release archive with installed OS dependencies for a network-free install. |
| `--local-ai` | Explicitly provision and select the managed local assistant, replacing any previous provider selection and GGUF paths. |
| `--prefix /absolute/path` | Choose the application location. The default is `~/.local`. User settings and model storage still follow XDG paths. |
| `--install-deps` | Ask the system package manager to install dependencies. |

Rerun the installer to upgrade. Without `--local-ai`, it preserves existing provider choices, including Offline and Cloud. To enable local inference later, open Settings, select **On-device GGUF**, click **Set up local AI** and save. You can also choose your own executable and compatible GGUF in that panel.

If a download fails, Portiko remains installed. Retry from Settings or run `./install.sh --local-ai` again. For diagnostics, `~/.local/lib/bloodfile/setup-ai --paths` provisions the files and prints the two paths without changing settings. A pre-existing model with a different checksum is left alone. Move it aside or select it manually if it is your own model.

The launcher appears as **Portiko**. Upgrading from Bloodfile keeps the `bloodfile` command as an alias, the `bloodfile.desktop` ID and the existing settings, model and plugin directories. No migration is required.

## Make Portiko the default file manager

The installer preserves your existing folder handler. To switch, first run `xdg-mime query default inode/directory` and save the desktop ID it prints. Then set Portiko as the handler and verify that the query returns `bloodfile.desktop`.

```sh
xdg-mime default bloodfile.desktop inode/directory
xdg-mime query default inode/directory
```

To switch back, use the desktop ID you saved in place of `bloodfile.desktop`. For Dolphin this is typically `org.kde.dolphin.desktop`. KDE's D-Bus FileManager1 service and app-specific “show in folder” commands are separate from this association.

## Requirements and storage

A release archive runs on a matching Linux architecture with compatible glibc, libstdc++, OpenMP and Qt 6 libraries (Widgets, Network, Concurrent, D-Bus, SVG and the appropriate Wayland or X11 platform plugin). Install Bash, Python 3, GNU coreutils, curl, CA certificates, tar, gzip, Git, GIO and xdg-utils. A source checkout additionally needs GNU Make, pkg-config, Clang 16 or newer, a C++20 compiler and Qt 6 development packages. The source installer finds Blood 0.0.28 or downloads a private copy.

The installer includes Image Tools, Duplicate Finder, Git Companion and Archive Inspector. Image Tools and its tests use Pillow 9.1+ with WebP support. The `--install-deps` option includes `python-pillow` on Arch and CachyOS, `python3-pil` on Debian and Ubuntu, or `python3-pillow` on Fedora. If Pillow is missing the installer warns you and leaves the other features available. All four tools work with `--offline`.

Install Ark for archive actions and a terminal emulator for the terminal shortcut. These desktop integrations are optional.

### Optional desktop services

For the [network and drive features](docs/guide.md#network-folders-and-kio) in the source build, install **KIO Fuse**, the relevant **KIO workers**, **kioclient** and **UDisks2** on the host. On CachyOS or Arch, use `sudo pacman -S --needed kio-fuse kio-extras kde-cli-tools udisks2`. On Debian or Ubuntu, use `sudo apt install kio-fuse kio-extras kde-cli-tools udisks2`. Use a desktop session with a D-Bus session bus and an authorization agent for protected mounts. Local browsing and existing Linux mounts work without these services.

### Local files

| Default path | Contents |
| --- | --- |
| `~/.local/lib/bloodfile/` | Application, desktop library, helper and bundled extensions |
| `~/.config/Bloodfile/Bloodfile.conf` | Settings under `XDG_CONFIG_HOME` |
| `~/.local/share/bloodfile/` | Versioned llama.cpp runtime and `models/MiniCPM5-2B-Q4_K_M.gguf` under `XDG_DATA_HOME` |
| `~/.cache/bloodfile/` | Private build compiler under `XDG_CACHE_HOME`, when needed |

The source installer supports x86-64 and AArch64 toolchains and AI downloads. The SHA-256 digests and filenames are pinned in `scripts/bootstrap.py` (or `build/bootstrap.py` in a release). Downloads come from [llama.cpp b10723](https://github.com/ggml-org/llama.cpp/releases/tag/b10723), [OpenBMB MiniCPM5-2B GGUF](https://huggingface.co/openbmb/MiniCPM5-2B-GGUF/tree/8ad02b786ab81e33d465e1c80562640c55ab2877) and [Blood v0.0.28](https://github.com/anomalyco/blood/releases/tag/v0.0.28). To supply these files locally, set `BLOODFILE_ARTIFACT_DIR` to an absolute directory containing the original files under their release filenames. The same checksums apply. Missing artifacts are downloaded when needed.

## Building a release

Run `make packages` on a Linux host of the target architecture. You need the build dependencies above, the official Blood distribution with its notices, Docker, curl and network access. The build uses a generic CPU target, compiles the Qt library on Debian 12 and verifies the pinned AppImage runtime. Outputs and `SHA256SUMS` go to `build/release/<version>/`.

| Native host | Package formats |
| --- | --- |
| x86-64 | Arch, DEB (amd64), Fedora, openSUSE and EL10 RPMs, AppImage, tar.gz |
| ARM64 (aarch64) | DEB (arm64), AppImage (aarch64) |

Run `bash tests/packages.sh` on a desktop with Xvfb, xdotool and the runtime dependencies installed. The test downloads distribution images and dependencies, installs and removes each native package in disposable containers and exercises the AppImage and any release archive on a virtual X display. Package manager logs are in `build/package-tests/`.

### GitHub Actions

[Linux packages](https://github.com/artes-dev/portiko/actions/workflows/linux.yml) builds both architectures on native runners for pull requests to `main`, pushes to `main`, numeric version tags and manual runs. Download `portiko-linux-x86_64` or `portiko-linux-aarch64` from a successful run for 14 days. Extract the ZIP and run `sha256sum -c SHA256SUMS` in its directory. Restore the AppImage executable bit with `chmod +x ./*.AppImage`.

Publishing a GitHub release starts a build from its tag. Use the exact version from `package.blood` without a leading `v`. After both builds and tests pass, the release job signs the packages, license, checksums and release manifest, verifies every signature against the checked-in public key and uploads the assets. It never replaces existing files. A tag push alone runs build checks. Ordinary CI artifacts are unsigned.

The `portiko-release` GitHub environment allows version tags only. Its `PORTIKO_SIGNING_SUBKEY` secret holds the ASCII-armored signing subkey for unattended signing. Keep the certification key and its encrypted backup outside CI. Before the signing subkey expires on 2029-12-30, create a new signing subkey under the same primary key, update `packaging/portiko-release.asc` with both public subkeys and replace the environment secret with the new signing subkey export. Run `bash tests/sign-release.sh` to exercise the signing checks with a disposable key.

Run `make bundle` on your target distro to build generic-CPU binaries in a clean temporary directory. Distribute the matching tarball and checksum from `build/`. The archive contains the app, extensions and installer. The recipient needs no compiler. Qt and glibc come from the recipient's OS, so rebuild for incompatible distro versions.

```sh
make bundle
(cd build && sha256sum -c portiko-*.tar.gz.sha256)
bash tests/install.sh build/portiko-*.tar.gz
```

The archive test uses a disposable home and blocks network downloads. Set `BLOODFILE_ARTIFACT_DIR` to include the full local AI setup in the test. For distro packaging, `make install PREFIX=/usr DESTDIR=/absolute/staging/path` stages application files without downloading AI resources or writing user preferences.

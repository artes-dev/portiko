#!/usr/bin/env bash
# Per-user installation from either the source checkout or a release bundle.
set -euo pipefail
cd "$(dirname "$0")"
prefix=$HOME/.local
deps=false
while (($#)); do
    case "$1" in
        --prefix) prefix=${2:?--prefix requires an absolute directory}; shift ;;
        --offline) : ;; # Compatibility with older release instructions.
        --install-deps) deps=true ;;
        -h|--help)
            cat <<'HELP'
Usage: ./install.sh [--prefix PATH] [--install-deps]
Installs Portiko under ~/.local or the specified prefix.
  --install-deps  Install required OS packages with the system package manager.
HELP
            exit ;;
        *) echo "Unknown option: $1. Try --help." >&2; exit 2 ;;
    esac
    shift
done

[[ $(uname -s) == Linux ]] || { echo "Portiko requires Linux." >&2; exit 1; }
[[ $prefix == /* ]] || { echo "Use an absolute --prefix." >&2; exit 2; }

# Distribution package installation is opt-in. Never run the app installer as root.
source_install=false
if [[ -f Makefile ]]; then source_install=true; fi
if $deps; then
    root=()
    if ((EUID != 0)); then root=(sudo); fi
    packages=(git xdg-utils desktop-file-utils xdg-desktop-portal)
    if [[ :${XDG_CURRENT_DESKTOP:-}: == *:KDE:* ]]; then
        packages+=(xdg-desktop-portal-kde)
    fi
    $source_install && packages+=(curl ca-certificates tar gzip)
    if command -v pacman >/dev/null; then
        packages+=(python python-pillow glib2 qt6-base qt6-svg gcc-libs poppler mpv ffmpeg perl-image-exiftool)
        $source_install && packages+=(make pkgconf gcc clang)
        "${root[@]}" pacman -S --needed "${packages[@]}"
    elif command -v apt-get >/dev/null; then
        packages+=(python3 python3-pil libglib2.0-bin qt6-qpa-plugins qt6-wayland poppler-utils libmpv2 ffmpeg libimage-exiftool-perl)
        # Some releases, including Ubuntu 24.04, use a t64 suffix.
        for lib in libqt6widgets6 libqt6openglwidgets6 libqt6concurrent6 libqt6dbus6 libqt6svg6; do
            if apt-cache show "${lib}t64" 2>/dev/null | grep '^Package:' >/dev/null; then
                packages+=("${lib}t64")
            else
                packages+=("$lib")
            fi
        done
        $source_install && packages+=(build-essential pkg-config clang qt6-base-dev libqt6opengl6-dev qt6-svg-dev libmpv-dev)
        "${root[@]}" apt-get install "${packages[@]}"
    elif command -v dnf >/dev/null; then
        packages+=(python3 python3-pillow glib2 qt6-qtbase-gui qt6-qtsvg qt6-qtwayland poppler-utils mpv-libs perl-Image-ExifTool)
        command -v ffmpeg >/dev/null || packages+=(ffmpeg-free)
        $source_install && packages+=(make gcc-c++ clang pkgconf-pkg-config qt6-qtbase-devel qt6-qtsvg-devel mpv-devel)
        "${root[@]}" dnf install "${packages[@]}"
    else
        echo "No supported package manager. See INSTALL.md for required packages." >&2
        exit 1
    fi
fi

required=(python3 git gio)
if $source_install; then required+=(make pkg-config clang c++ curl tar); fi
for command in "${required[@]}"; do
    command -v "$command" >/dev/null || {
        echo "Missing $command. Run ./install.sh --install-deps or see INSTALL.md." >&2
        exit 1
    }
done
if ! python3 -c 'from PIL import Image, features; assert Image.Resampling and features.check("webp")' 2>/dev/null; then
    echo "Image Tools needs Pillow 9.1+ with WebP support. Run ./install.sh --install-deps or see INSTALL.md." >&2
fi
if $source_install; then
    pkg-config --exists Qt6Widgets Qt6OpenGLWidgets Qt6Svg Qt6Concurrent Qt6DBus mpv || {
        echo "Missing Qt 6 or libmpv development libraries. Run ./install.sh --install-deps." >&2
        exit 1
    }
    ccpath=$(python3 scripts/bootstrap.py --compiler)
    PATH="$(dirname "$ccpath"):$PATH" BLOOD_CPU=generic make -j2 all
fi
for file in build/bloodfile build/libbloodfile-qt.so build/plugins/inspectors/markdown; do
    if ! libs=$(ldd "$file" 2>&1) || [[ $libs == *"not found"* ]]; then
        echo "$libs" >&2
        echo "Missing or incompatible runtime libraries. See INSTALL.md or rebuild locally." >&2
        exit 1
    fi
done
build/bloodfile --version
DESTDIR='' bash scripts/install-files.sh "$prefix"
if command -v update-desktop-database >/dev/null; then
    update-desktop-database "$prefix/share/applications" || true
fi
echo "Installed $prefix/bin/portiko"

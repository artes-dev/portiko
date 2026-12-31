#!/usr/bin/env bash
# Per-user installation from either the source checkout or a release bundle.
set -euo pipefail
cd "$(dirname "$0")"
prefix=$HOME/.local
model=auto
deps=false
while (($#)); do
    case "$1" in
        --prefix) prefix=${2:?--prefix requires an absolute directory}; shift ;;
        --offline) model=skip ;;
        --local-ai) model=force ;;
        --install-deps) deps=true ;;
        -h|--help)
            cat <<'HELP'
Usage: ./install.sh [--prefix PATH] [--offline | --local-ai] [--install-deps]
Installs Portiko under ~/.local and sets up a CPU model on first install (~1.6 GB).
  --offline       Skip AI downloads and preserve any existing provider.
  --local-ai      Explicitly set up and select the managed model, even on upgrade.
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
    packages=(curl ca-certificates tar gzip git xdg-utils desktop-file-utils)
    if command -v pacman >/dev/null; then
        packages+=(python python-pillow glib2 qt6-base qt6-svg gcc-libs poppler)
        $source_install && packages+=(make pkgconf gcc clang)
        "${root[@]}" pacman -S --needed "${packages[@]}"
    elif command -v apt-get >/dev/null; then
        packages+=(python3 python3-pil libglib2.0-bin qt6-qpa-plugins qt6-wayland libgomp1 poppler-utils)
        # Some releases, including Ubuntu 24.04, use a t64 suffix.
        for lib in libqt6widgets6 libqt6network6 libqt6concurrent6 libqt6dbus6 libqt6svg6; do
            if apt-cache show "${lib}t64" 2>/dev/null | grep '^Package:' >/dev/null; then
                packages+=("${lib}t64")
            else
                packages+=("$lib")
            fi
        done
        $source_install && packages+=(build-essential pkg-config clang qt6-base-dev qt6-svg-dev)
        "${root[@]}" apt-get install "${packages[@]}"
    elif command -v dnf >/dev/null; then
        packages+=(python3 python3-pillow glib2 qt6-qtbase-gui qt6-qtsvg qt6-qtwayland libgomp poppler-utils)
        $source_install && packages+=(make gcc-c++ clang pkgconf-pkg-config qt6-qtbase-devel qt6-qtsvg-devel)
        "${root[@]}" dnf install "${packages[@]}"
    else
        echo "No supported package manager. See INSTALL.md for required packages." >&2
        exit 1
    fi
fi

required=(python3 curl tar git gio)
if $source_install; then required+=(make pkg-config clang c++); fi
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
    pkg-config --exists Qt6Widgets Qt6Network Qt6Svg Qt6Concurrent Qt6DBus || {
        echo "Missing Qt 6 development libraries. Run ./install.sh --install-deps." >&2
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

config=${XDG_CONFIG_HOME:-$HOME/.config}/Bloodfile/Bloodfile.conf
if [[ $model == skip ]]; then
    echo "AI setup skipped. Offline commands work without a model."
elif [[ $model == auto && -f $config ]] && grep -qE '^(mode|server|gguf|cloudUrl|localUrl)=' "$config"; then
    echo "Preserved existing assistant settings."
else
    echo "Setting up local AI with llama.cpp and MiniCPM5-2B (~1.6 GB on first install)."
    if ! paths=$("$prefix/lib/bloodfile/setup-ai" --paths); then
        echo "Portiko is installed. Retry AI setup with ./install.sh --local-ai." >&2
        exit 1
    fi
    python3 - "$config" "$paths" "$model" <<'PY'
import json
import os
import sys
import tempfile
from pathlib import Path

config = Path(sys.argv[1])
server, model = sys.argv[2].splitlines()
config.parent.mkdir(parents=True, exist_ok=True)
if config.is_symlink():
    sys.exit("Settings are symlinked. Select the model from Portiko settings.")
lines = config.read_text().splitlines() if config.exists() else []
values = {"mode": "1", "server": server, "gguf": model}
if "[General]" not in lines:
    lines[0:0] = ["[General]"]
begin = lines.index("[General]") + 1
end = next((i for i in range(begin, len(lines)) if lines[i].startswith("[")), len(lines))
keep = [line for line in lines[begin:end] if line.partition("=")[0] not in values]
if len(keep) != end - begin and sys.argv[3] != "force":
    sys.exit("Assistant settings changed during setup. Choose the model from Settings.")
lines[begin:end] = ["mode=1", "server=" + json.dumps(server, ensure_ascii=False),
                    "gguf=" + json.dumps(model, ensure_ascii=False)] + keep
with tempfile.NamedTemporaryFile(mode="w", dir=config.parent, delete=False) as temp:
    temp.write("\n".join(lines) + "\n")
os.replace(temp.name, config)
PY
    echo "Local AI selected. Open a new Portiko window and press Ctrl+K."
fi

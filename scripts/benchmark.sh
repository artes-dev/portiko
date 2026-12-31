#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
test -x build/bloodfile || make
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
export XDG_CONFIG_HOME=$tmp/config XDG_DATA_HOME=$tmp/data XDG_CACHE_HOME=$tmp/cache
export QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 LANG=C.UTF-8 LC_ALL=C.UTF-8
unset WAYLAND_DISPLAY
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME"
xvfb-run -a -s '-screen 0 1440x920x24 -dpi 96' dbus-run-session -- python3 scripts/benchmark.py "$@"

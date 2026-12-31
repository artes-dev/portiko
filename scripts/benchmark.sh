#!/usr/bin/env bash
# Everything, including Qt/KDE's persistent state, lives in a disposable profile.
set -euo pipefail
cd "$(dirname "$0")/.."
make all >/dev/null
base=$(realpath "${BF_BENCH_DIR:-$HOME/.cache}")
tmp=$(mktemp -d -p "$base" portiko-bench-XXXXXXXX)
trap 'rm -r -- "$tmp"' EXIT
export HOME=$tmp XDG_CONFIG_HOME=$tmp/.config XDG_DATA_HOME=$tmp/.local/share
export XDG_CACHE_HOME=$tmp/.cache XDG_STATE_HOME=$tmp/.local/state XDG_RUNTIME_DIR=$tmp/runtime
export GIT_CEILING_DIRECTORIES=$tmp QT_QPA_PLATFORM=xcb QT_SCALE_FACTOR=1 LANG=C.UTF-8 LC_ALL=C.UTF-8
export XDG_SESSION_TYPE=x11
unset WAYLAND_DISPLAY SESSION_MANAGER XDG_SESSION_ID
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_CACHE_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
cp /usr/share/color-schemes/BreezeLight.colors "$XDG_CONFIG_HOME/kdeglobals"
mkdir -p build/benchmark
xvfb-run -a -s '-screen 0 1440x920x24 -dpi 96' dbus-run-session -- \
    python3 -u scripts/benchmark.py "$@" 2>build/benchmark/session.log || {
    tail -20 build/benchmark/session.log >&2
    exit 1
}

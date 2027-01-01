#!/usr/bin/env bash
# Compare two committed standard builds. The probe is identical in both.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
root=$(mktemp -d "$PWD/build/workflows.XXXXXXXX")
trap 'rm -rf -- "$root"' EXIT
before=$(git rev-parse --verify "$1^{commit}")
after=$(git rev-parse --verify "$2^{commit}")
shift 2
compile() {
    local dest=$root/$1
    mkdir -p "$dest"
    git archive "$2" | tar -x -C "$dest"
    make -s -C "$dest" build/portiko build/brand.cpp >&2
    local flags=()
    if [[ -e $dest/native/search_index.hpp ]]; then flags+=(-DPORTIKO_INDEXED); fi
    "${CXX:-g++}" -std=c++20 -fPIC -fvisibility=hidden -O2 -shared -I"$dest" "${flags[@]}" \
        tests/workflow_benchmark.cpp "$dest/build/brand.cpp" -o "$dest/build/libbloodfile-qt.so" \
        $(pkg-config --cflags mpv) $(pkg-config --cflags --libs Qt6Widgets Qt6OpenGLWidgets Qt6Svg Qt6Concurrent Qt6DBus) -Wl,-z,defs
}
compile before "$before" &
pid=$!
compile after "$after" || { wait "$pid"; exit 1; }
wait "$pid"
dbus-run-session -- xvfb-run -a -s '-screen 0 1600x900x24 -nolisten tcp' \
    python3 scripts/benchmark_workflows.py "$root" "$before" "$after" "$@"

#!/usr/bin/env bash
# Exercise DirectoryRows in isolation. Round 0 warms the two executables.
set -euo pipefail
if (( $# < 2 || $# > 3 )) || [[ $# == 3 && $3 != --publish ]]; then
    echo "Usage: $0 baseline-revision candidate-revision [--publish]" >&2
    exit 2
fi
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
base=$(git rev-parse --verify --short=7 --end-of-options "$1^{commit}")
candidate=$(git rev-parse --verify --short=7 --end-of-options "$2^{commit}")
read -ra qt_flags <<< "$(pkg-config --cflags --libs Qt6Core)"
for rev in "$base" "$candidate"; do
    mkdir "$tmp/$rev"
    git show "$rev:native/listing.hpp" > "$tmp/$rev/listing.hpp"
    g++ -std=c++20 -O2 -fPIC -I"$tmp/$rev" tests/metadata_benchmark.cpp \
        -o "$tmp/$rev/test" "${qt_flags[@]}"
done
shift 2
printf 'round,profile,revision,'
if (( $# )); then printf 'packed,pack_ms,resident_kib,'; fi
echo 'append_ms,sort_ms,check_ms,max_rss_kib,checksum'
for i in {0..6}; do
    order=("$base" "$candidate")
    if ((i % 2 == 0)); then order=("$candidate" "$base"); fi
    for profile in shared created distinct mixed; do
        for rev in "${order[@]}"; do
            row=$("$tmp/$rev/test" "$profile" "$@")
            echo "$i,$profile,$rev,$row"
        done
    done
done

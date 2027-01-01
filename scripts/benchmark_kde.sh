#!/usr/bin/env bash
# Run the complete paired KDE study using two separate Portiko checkouts.
set -euo pipefail
if (( $# != 3 )); then
    echo "Usage: $0 baseline-checkout candidate-checkout new-output-directory" >&2
    exit 2
fi
base=$(realpath -e "$1")
candidate=$(realpath -e "$2")
out=$(realpath -m "$3")
cd "$(dirname "$0")/.."

for tree in "$base" "$candidate"; do
    git -C "$tree" diff --quiet HEAD -- || {
        echo "Use a clean checkout for the build at $tree" >&2
        exit 1
    }
done
if [[ $(git -C "$base" rev-parse HEAD) == "$(git -C "$candidate" rev-parse HEAD)" ]]; then
    echo "The two checkouts must be at different revisions" >&2
    exit 1
fi
# A new directory prevents any previous samples from being reused or overwritten.
mkdir -- "$out"
tmp=$(mktemp -d)
trap 'rm -r -- "$tmp"' EXIT
for tree in "$base" "$candidate"; do
    make -C "$tree" all gpu-probe build/render-benchmark
done
dbus-run-session -- bash scripts/benchmark_wayland.sh python3 scripts/benchmark_pair.py \
    quick "$base" "$out/quick.json" --candidate "$candidate" --rounds 5

bash "$candidate/scripts/benchmark.sh" --baseline "$base" --runs 20
cp "$candidate"/build/benchmark/comparison/{samples.csv,environment.json} "$out/"

# Keep mapped library pages independent, even with another Portiko process open.
mkdir "$tmp/ref" "$tmp/candidate"
cp -a "$base"/build/{bloodfile,libbloodfile-qt.so,plugins} "$tmp/ref/"
cp -a "$candidate"/build/{bloodfile,libbloodfile-qt.so,plugins} "$tmp/candidate/"
python3 scripts/memory.py "$tmp/ref/bloodfile" "$tmp/candidate/bloodfile" \
    --runs 5 --output "$out/memory.csv"

dbus-run-session -- bash scripts/benchmark_wayland.sh env QT_STYLE_OVERRIDE=Fusion \
    python3 scripts/benchmark_pair.py media "$base" "$out/media.json" --candidate "$candidate" --rounds 5
python3 scripts/benchmark_kde_report.py "$out"

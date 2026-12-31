#!/usr/bin/env bash
# Test a compiler-free release with disposable settings. No network or root.
set -euo pipefail
archive=${1:?Provide the tarball created by make bundle}
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
export HOME="$work/home" XDG_CONFIG_HOME="$work/config" XDG_DATA_HOME="$work/data dir" XDG_CACHE_HOME="$work/cache"
export PATH="$work/shim:$PATH"
config="$XDG_CONFIG_HOME/Bloodfile/Bloodfile.conf"
prefix="$HOME/.local"
mkdir -p "$HOME" "$work/shim" "$work/release"
tar -xzf "$archive" --strip-components=1 -C "$work/release"
cd "$work/release"
# The README should render from an extracted archive without a source checkout.
for doc in LICENSE README.md INSTALL.md EXTENSIONS.md docs/guide.md \
           notices/blood/{LICENSE,THIRD-PARTY-NOTICES.md,UNICODE-LICENSE.txt} \
           docs/benchmarks/{desktop.svg,results.md,samples.csv,environment.json} \
           docs/benchmarks/comparison/{results.md,samples.csv,environment.json}; do
    test -s "$doc"
done
grep -Fq '(docs/benchmarks/desktop.svg)' README.md
mapfile -t screenshots < <(grep -oE 'docs/screenshots/[a-z0-9-]+\.png' README.md)
test "${#screenshots[@]}" -ge 2
for shot in "${screenshots[@]}"; do
    test -s "$shot"
done

for name in blood make curl sudo; do
    # shellcheck disable=SC2016 # Expanded by the shim when invoked.
    printf '#!/bin/sh\necho "$0" >> "$HOME/unexpected"\nexit 42\n' > "$work/shim/$name"
    chmod +x "$work/shim/$name"
done

dest="$HOME/with spaces"
mkdir -p "$dest/bin"
echo "unrelated" > "$dest/bin/portiko"
if ./install.sh --offline --prefix "$dest" >"$work/log" 2>&1; then exit 1; fi
grep -Fx "unrelated" "$dest/bin/portiko"
rm "$dest/bin/portiko"
./install.sh --offline --prefix "$dest"
cmp LICENSE "$dest/share/licenses/portiko/LICENSE"
"$dest/bin/portiko" --version | grep '^Portiko '
test "$dest/bin/portiko" -ef "$dest/bin/bloodfile"
launcher="$dest/share/applications/bloodfile.desktop"
grep -Fx 'Name=Portiko' "$launcher"
grep -Fx 'Icon=portiko' "$launcher"
grep -Fx "Exec=\"$dest/bin/portiko\" %f" "$launcher"
icons="$dest/share/icons/hicolor"
cmp assets/portiko/portiko.svg "$icons/scalable/apps/portiko.svg"
for size in 16 22 32 48 64 128 256 512 1024; do
    cmp "assets/portiko/portiko-$size.png" "$icons/${size}x${size}/apps/portiko.png"
done
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate "$launcher"
fi
test ! -e "$config"
test ! -e "$XDG_DATA_HOME/bloodfile"

# A bad download must leave the installer retryable and settings untouched.
mkdir -p "$work/bad" "$(dirname "$config")"
printf '[General]\ntheme=light\n\n[Group]\ncustom=true\n' > "$config"
cp "$config" "$work/original"
for arch in x64 arm64; do
    printf 'truncated' > "$work/bad/llama-b10723-bin-ubuntu-$arch.tar.gz"
done
if BLOODFILE_ARTIFACT_DIR="$work/bad" ./install.sh >"$work/log" 2>&1; then exit 1; fi
grep -F 'SHA-256 mismatch' "$work/log"
cmp "$config" "$work/original"
test -z "$(find "$XDG_DATA_HOME/bloodfile" -mindepth 1 -print -quit)"
"$prefix/bin/bloodfile" --version
test -x "$prefix/lib/bloodfile/setup-ai"
test -x "$prefix/lib/bloodfile/plugins/inspectors/markdown"
cmp "build/plugins/Storage breakdown.json" "$prefix/lib/bloodfile/plugins/Storage breakdown.json"
test -f plugins/digest.py.json
for name in archive-inspector.py duplicate-finder git-companion.py image-tools.py; do
    target="$prefix/lib/bloodfile/plugins/$name"
    test -x "$target"
    cmp "build/plugins/$name" "$target"
    cmp "build/plugins/$name.json" "$target.json"
done

printf '[General]\nmode=3\ncloudModel=user-custom\n' > "$config"
cp "$config" "$work/previous"
./install.sh
cmp "$config" "$work/previous"

# Optional full install with the genuine release artifacts seeded by the caller.
if [[ -n "${BLOODFILE_ARTIFACT_DIR:-}" ]]; then
    cp "$work/original" "$config"
    ./install.sh
    grep -qx 'mode=1' "$config"
    grep -qx 'theme=light' "$config"
    grep -qx 'custom=true' "$config"
    "$prefix/lib/bloodfile/setup-ai" --paths > "$work/paths"
    mapfile -t files < "$work/paths"
    test "${#files[@]}" -eq 2
    test -x "${files[0]}"
    test -s "${files[1]}"
    grep -Fx "server=\"${files[0]}\"" "$config"
    grep -Fx "gguf=\"${files[1]}\"" "$config"
    cp "$work/previous" "$config"
    ./install.sh --local-ai
    grep -qx 'mode=1' "$config"
    grep -qx 'cloudModel=user-custom' "$config"
    printf 'other user data' > "${files[1]}"
    if ./install.sh --local-ai >"$work/log" 2>&1; then exit 1; fi
    grep -Fx 'other user data' "${files[1]}"
fi
test ! -e "$HOME/unexpected"
echo 'Bundle installation, retry and settings checks passed'

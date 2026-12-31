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
for name in blood make curl sudo; do
    # shellcheck disable=SC2016 # Expanded by the shim when invoked.
    printf '#!/bin/sh\necho "$0" >> "$HOME/unexpected"\nexit 42\n' > "$work/shim/$name"
    chmod +x "$work/shim/$name"
done

./install.sh --offline --prefix "$HOME/with spaces"
"$HOME/with spaces/bin/bloodfile" --version
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate "$HOME/with spaces/share/applications/bloodfile.desktop"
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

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
           docs/benchmarks/{desktop.svg,results.md,samples.csv,environment.json,memory.json} \
           docs/benchmarks/workflows/{README.md,results.md,runs.json} \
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
if ./install.sh --prefix "$dest" >"$work/log" 2>&1; then exit 1; fi
grep -Fx "unrelated" "$dest/bin/portiko"
rm "$dest/bin/portiko"
icons="$dest/share/icons/hicolor"
mkdir -p "$icons/scalable/apps"
echo 'old logo' > "$icons/scalable/apps/bloodfile.svg"
./install.sh --prefix "$dest"
cmp LICENSE "$dest/share/licenses/portiko/LICENSE"
"$dest/bin/portiko" --version | grep '^Portiko '
test "$dest/bin/portiko" -ef "$dest/bin/bloodfile"
launcher="$dest/share/applications/bloodfile.desktop"
grep -Fx 'Name=Portiko' "$launcher"
grep -Fx 'Icon=portiko' "$launcher"
grep -Fx 'StartupWMClass=bloodfile' "$launcher"
grep -Fx "Exec=\"$dest/bin/portiko\" %u" "$launcher"
cmp assets/portiko/portiko.svg "$icons/scalable/apps/portiko.svg"
test "$icons/scalable/apps/bloodfile.svg" -ef "$icons/scalable/apps/portiko.svg"
for size in 16 22 32 48 64 128 256 512 1024; do
    cmp "assets/portiko/portiko-$size.png" "$icons/${size}x${size}/apps/portiko.png"
    test "$icons/${size}x${size}/apps/bloodfile.png" -ef "$icons/${size}x${size}/apps/portiko.png"
done
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate "$launcher"
fi
test ! -e "$config"
test ! -e "$XDG_DATA_HOME/bloodfile"

# A running Plasma session needs a refresh on upgrade, but packaging must
# never talk to the host session. Use stand-ins for the optional tools.
(
    mkdir "$work/desktop-tools"
    export PATH="$work/desktop-tools:$PATH"
    export XDG_CURRENT_DESKTOP=KDE DBUS_SESSION_BUS_ADDRESS=disabled
    for name in gtk-update-icon-cache kbuildsycoca6 dbus-send; do
        cat > "$work/desktop-tools/$name" <<'SH'
#!/bin/sh
echo "${0##*/} $*" >> "$HOME/refresh"
SH
        chmod +x "$work/desktop-tools/$name"
    done
    XDG_DATA_HOME="$dest/share" DESTDIR="$work/staging" bash scripts/install-files.sh "$dest"
    test ! -e "$HOME/refresh"
    touch "$icons/icon-theme.cache"
    XDG_DATA_HOME="$dest/share" bash scripts/install-files.sh "$dest"
    grep -Fx "gtk-update-icon-cache -qft $icons" "$HOME/refresh"
    grep -q '^kbuildsycoca6 ' "$HOME/refresh"
    grep -Fx 'dbus-send --session --type=signal /KIconLoader org.kde.KIconLoader.iconChanged int32:0' "$HOME/refresh"
)

# Preserve previous settings and unrelated files on upgrade.
mkdir -p "$(dirname "$config")" "$prefix/lib/bloodfile"
printf 'local script' > "$prefix/lib/bloodfile/bootstrap.py"
cat > "$prefix/lib/bloodfile/setup-ai" <<'SH'
#!/usr/bin/env bash
set -eu
exec python3 "$(dirname "$0")/bootstrap.py" "$@"
SH
printf '[General]\ntheme=light\n\n[Group]\ncustom=true\n' > "$config"
cp "$config" "$work/original"
./install.sh --offline
cmp "$config" "$work/original"
test ! -e "$XDG_DATA_HOME/bloodfile"
"$prefix/bin/bloodfile" --version
test ! -e "$prefix/lib/bloodfile/setup-ai"
test ! -e "$dest/lib/bloodfile/bootstrap.py"
grep -Fx 'local script' "$prefix/lib/bloodfile/bootstrap.py"
test -x "$prefix/lib/bloodfile/plugins/inspectors/markdown"
cmp "build/plugins/Storage breakdown.json" "$prefix/lib/bloodfile/plugins/Storage breakdown.json"
test -f plugins/digest.py.json
for name in archive-inspector.py duplicate-finder git-companion.py image-tools.py cloud-drives.py; do
    target="$prefix/lib/bloodfile/plugins/$name"
    test -x "$target"
    cmp "build/plugins/$name" "$target"
    cmp "build/plugins/$name.json" "$target.json"
done

test ! -e "$HOME/unexpected"
echo 'Bundle installation, upgrade and settings checks passed'

#!/usr/bin/env bash
# Shared by make install and the prebuilt archive. Run from its project root.
set -euo pipefail
prefix=${1:?absolute install prefix required}
root=${DESTDIR:-}$prefix
case "$prefix" in
    /*) ;;
    *) echo "Choose an absolute install prefix." >&2; exit 1 ;;
esac
case "$prefix" in
    *[$'\n\r\t']*|*[\"\`\\\$%]*)
        echo "Unsupported special character in desktop launcher path." >&2; exit 1 ;;
esac
target=../lib/bloodfile/bloodfile
for command in portiko bloodfile; do
    path="$root/bin/$command"
    if [[ -e "$path" || -L "$path" ]] && [[ $(readlink "$path" || true) != "$target" ]]; then
        echo "Another file owns $path. Choose another --prefix." >&2
        exit 1
    fi
done
app="$root/lib/bloodfile"
# Retire only the unmodified helpers shipped by the per-user 0.1.1 installer.
# Leave user data, locally edited scripts and symlinks alone.
if [[ -z ${DESTDIR:-} && -d "$app" ]]; then
    (
        cd "$app"
        for entry in \
            "aa0704b3b6fa428e2ec14552ab34bd6deb76f214009dcbff2716b485c80bc3c8  setup-ai" \
            "6e07dc775c6167dc1328e8c46a8579e91f52329574bdeb3c969de98a7e685991  bootstrap.py"; do
            file=${entry##* }
            if [[ -f $file && ! -L $file ]] && sha256sum --check --status <<< "$entry"; then
                rm -- "$file"
            fi
        done
    )
fi
for name in archive-inspector.py duplicate-finder git-companion.py image-tools.py cloud-drives.py; do
    install -Dm755 "build/plugins/$name" "$app/plugins/$name"
    install -Dm644 "build/plugins/$name.json" "$app/plugins/$name.json"
done
for name in bloodfile libbloodfile-qt.so 'plugins/Storage breakdown' plugins/inspectors/markdown; do
    install -Dm755 "build/$name" "$app/$name"
done
for name in 'plugins/Storage breakdown.json' plugins/inspectors/markdown.json; do
    install -Dm644 "build/$name" "$app/$name"
done
install -d "$root/bin" "$root/share/applications"
install -Dm644 LICENSE "$root/share/licenses/portiko/LICENSE"
ln -sfnT "$target" "$root/bin/portiko"
ln -sfnT "$target" "$root/bin/bloodfile"
icons="$root/share/icons/hicolor"
# Plasma can look up a pinned launcher by its stable desktop ID before the
# window supplies an icon. Replace the old Bloodfile artwork on upgrades too.
install -Dm644 assets/portiko/portiko.svg "$icons/scalable/apps/portiko.svg"
ln -sfnT portiko.svg "$icons/scalable/apps/bloodfile.svg"
for file in assets/portiko/portiko-*.png; do
    size=${file##*-}
    size=${size%.png}
    dir="$icons/${size}x${size}/apps"
    install -Dm644 "$file" "$dir/portiko.png"
    ln -sfnT portiko.png "$dir/bloodfile.png"
done
touch "$icons"
exe="$prefix/bin/portiko"
# xdg-mime's command lookup can reject needlessly quoted paths.
[[ "$exe" =~ ^[a-zA-Z0-9_./+-]+$ ]] || exe="\"$exe\""
tmp=$(mktemp "$root/share/applications/.bloodfile.XXXXXXXX")
trap 'rm -f -- "$tmp"' EXIT
while IFS= read -r line; do
    if [[ "$line" == Exec=* ]]; then printf 'Exec=%s %%u\n' "$exe"
    else printf '%s\n' "$line"; fi
done < bloodfile.desktop > "$tmp"
chmod 644 "$tmp"
mv -fT "$tmp" "$root/share/applications/bloodfile.desktop"

# Package managers run their own cache hooks. Never notify the host desktop
# while staging packages or installing to a different data directory.
if [[ -z ${DESTDIR:-} && "$prefix/share" == "${XDG_DATA_HOME:-$HOME/.local/share}" ]]; then
    if [[ -f "$icons/icon-theme.cache" ]] && command -v gtk-update-icon-cache >/dev/null; then
        gtk-update-icon-cache -qft "$icons" || true
    fi
    if [[ -n ${DBUS_SESSION_BUS_ADDRESS:-} && :${XDG_CURRENT_DESKTOP:-}: == *:KDE:* ]]; then
        if command -v kbuildsycoca6 >/dev/null; then
            kbuildsycoca6 || true
        fi
        # KIconLoader::emitChange(Desktop) invalidates Plasma's in-memory icons.
        if command -v dbus-send >/dev/null; then
            dbus-send --session --type=signal /KIconLoader org.kde.KIconLoader.iconChanged int32:0 || true
        fi
    fi
fi

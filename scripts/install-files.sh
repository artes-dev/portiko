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
for name in archive-inspector.py duplicate-finder git-companion.py image-tools.py; do
    install -Dm755 "build/plugins/$name" "$app/plugins/$name"
    install -Dm644 "build/plugins/$name.json" "$app/plugins/$name.json"
done
for name in bloodfile libbloodfile-qt.so setup-ai 'plugins/Storage breakdown' plugins/inspectors/markdown; do
    install -Dm755 "build/$name" "$app/$name"
done
for name in bootstrap.py 'plugins/Storage breakdown.json' plugins/inspectors/markdown.json; do
    install -Dm644 "build/$name" "$app/$name"
done
install -d "$root/bin" "$root/share/applications"
install -Dm644 LICENSE "$root/share/licenses/portiko/LICENSE"
ln -sfnT "$target" "$root/bin/portiko"
ln -sfnT "$target" "$root/bin/bloodfile"
icons="$root/share/icons/hicolor"
install -Dm644 assets/portiko/portiko.svg "$icons/scalable/apps/portiko.svg"
for file in assets/portiko/portiko-*.png; do
    size=${file##*-}
    size=${size%.png}
    install -Dm644 "$file" "$icons/${size}x${size}/apps/portiko.png"
done
touch "$icons"
exe="$prefix/bin/portiko"
# xdg-mime's command lookup can reject needlessly quoted paths.
[[ "$exe" =~ ^[a-zA-Z0-9_./+-]+$ ]] || exe="\"$exe\""
tmp=$(mktemp "$root/share/applications/.bloodfile.XXXXXXXX")
trap 'rm -f -- "$tmp"' EXIT
while IFS= read -r line; do
    if [[ "$line" == Exec=* ]]; then printf 'Exec=%s %%f\n' "$exe"
    else printf '%s\n' "$line"; fi
done < bloodfile.desktop > "$tmp"
chmod 644 "$tmp"
mv -fT "$tmp" "$root/share/applications/bloodfile.desktop"

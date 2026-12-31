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
app="$root/lib/bloodfile"
for name in bloodfile libbloodfile-qt.so setup-ai 'plugins/Storage breakdown' plugins/inspectors/markdown; do
    install -Dm755 "build/$name" "$app/$name"
done
for name in bootstrap.py plugins/inspectors/markdown.json; do
    install -Dm644 "build/$name" "$app/$name"
done
install -d "$root/bin" "$root/share/applications"
ln -sfn ../lib/bloodfile/bloodfile "$root/bin/bloodfile"
install -Dm644 bloodfile.svg "$root/share/icons/hicolor/scalable/apps/bloodfile.svg"
exe="$prefix/bin/bloodfile"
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

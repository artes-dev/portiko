#!/usr/bin/env bash
# Use a private Qt installation. Keep its paths out of programs opened by Portiko.
set -euo pipefail
image="out/portiko-$1-$2.AppImage"
sys=/usr/lib/$(dpkg-architecture -qDEB_HOST_MULTIARCH)
cp -a root AppDir
app=AppDir/usr/lib/bloodfile
qt="$app/qt"
notices=AppDir/usr/share/doc/portiko/notices
mkdir -p "$qt"/{lib,plugins}
install -Dm644 runtime-LICENSE "$notices/appimage/LICENSE"
cp -LR /usr/share/common-licenses "$notices/"
cat >AppDir/AppRun <<'EOF'
#!/bin/sh
exec "$(dirname "$0")/usr/bin/portiko" "$@"
EOF
chmod +x AppDir/AppRun
cp AppDir/usr/share/icons/hicolor/256x256/apps/portiko.png AppDir/
ln -s portiko.png AppDir/.DirIcon
cp "/work/portiko-$1-linux-$2/bloodfile.desktop" AppDir/portiko.desktop
cp AppDir/portiko.desktop AppDir/usr/share/applications/bloodfile.desktop
desktop-file-validate AppDir/portiko.desktop
printf '[Paths]\nPrefix=qt\nLibraries=lib\nPlugins=plugins\n' >"$app/qt.conf"

# Keep platform graphics drivers, libc, OpenSSL and the font stack on the host.
for file in "$sys"/libQt6{Widgets,Core,DBus,Gui,OpenGL,Svg,Network,Concurrent,XcbQpa,WaylandClient,WaylandEglClientHwIntegration,WlShellIntegration}.so.6 \
    "$sys"/libicu{uc,i18n,data}.so.72 "$sys"/lib{b2.so.1,double-conversion.so.3,md4c.so.0,pcre2-16.so.0,jpeg.so.62,proxy.so.1} \
    "$sys"/libxcb-*.so.* "$sys"/libxkbcommon{,-x11}.so.0; do
    # The xcb glob includes versioned symlink targets as well as the SONAME.
    [[ $file != *.so.*.* ]] || continue
    cp -L "$file" "$qt/lib/"
    echo "$file" >>files
done
for file in "$sys"/qt6/plugins/{iconengines,imageformats,platforminputcontexts,tls,wayland-*-client,wayland-shell-integration,xcbglintegrations}/*.so \
    "$sys"/qt6/plugins/platforms/libq{offscreen,xcb,wayland-egl,wayland-generic}.so; do
    plugin="$qt/plugins/${file#*/qt6/plugins/}"
    install -Dm755 "$file" "$plugin"
    patchelf --force-rpath --set-rpath "\$ORIGIN/../../lib" "$plugin"
    echo "$file" >>files
done
patchelf --force-rpath --set-rpath "\$ORIGIN/qt/lib" "$app/libbloodfile-qt.so"
# Record the actual upstream versions, corresponding source locations and licenses.
xargs dpkg-query -S <files | cut -d: -f1 | sort -u >packages
while read -r package; do
    install -Dm644 "/usr/share/doc/$package/copyright" "$notices/$package/copyright"
    dpkg-query -W -f='${binary:Package} ${Version} https://snapshot.debian.org/package/${source:Package}/${source:Version}/\n' "$package"
done <packages >"$notices/debian-sources.txt"
ldd "$app/libbloodfile-qt.so" >linked
grep -q 'libQt6Core.so.6 => .*qt/lib/' linked
if grep -q 'not found' linked; then cat linked >&2; exit 1; fi

mksquashfs AppDir payload.squashfs -noappend -all-root \
    -comp zstd -processors 4 -no-progress
cat runtime payload.squashfs >"$image"
chmod +x "$image"
[[ $("$image" --appimage-extract-and-run --version) == "Portiko $1" ]]

#!/usr/bin/env bash
# Run in the release builder, with the staged system install in /work/root.
set -euo pipefail
version=$1
arch=$2
deb_arch=$(dpkg --print-architecture)
case "$arch/$deb_arch" in
    x86_64/amd64|aarch64/arm64) ;;
    *) echo "Host $arch and Debian $deb_arch do not match" >&2; exit 1 ;;
esac
desktop-file-validate root/usr/share/applications/bloodfile.desktop
install -m644 /recipes/debian.copyright root/usr/share/doc/portiko/copyright
size=$(du -sk root | cut -f1)
mkdir root/DEBIAN
sed -e "s/@VERSION@/$version/" -e "s/@SIZE@/$size/" -e "s/@ARCH@/$deb_arch/" \
    /recipes/debian.control >root/DEBIAN/control
dpkg-deb --root-owner-group -Zxz --build root "out/portiko_${version}-1_${deb_arch}.deb"
mv root/DEBIAN .
mv root/usr/share/doc/portiko/copyright DEBIAN/
if [[ $arch == x86_64 ]]; then
    for flavor in fedora suse el10; do
        rpmbuild -bb --define '_topdir /work/rpmbuild' --define '_buildhost portiko-builder' \
            --define "portiko_version $version" --define "flavor $flavor" /recipes/portiko.spec
    done
    cp rpmbuild/RPMS/x86_64/*.rpm out/
fi
bash /recipes/appimage.sh "$version" "$arch"

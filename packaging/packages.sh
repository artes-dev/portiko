#!/usr/bin/env bash
# Run in the release builder, with the staged system install in /work/root.
set -euo pipefail
version=$1
desktop-file-validate root/usr/share/applications/bloodfile.desktop
install -m644 /recipes/debian.copyright root/usr/share/doc/portiko/copyright
size=$(du -sk root | cut -f1)
mkdir root/DEBIAN
sed -e "s/@VERSION@/$version/" -e "s/@SIZE@/$size/" /recipes/debian.control >root/DEBIAN/control
dpkg-deb --root-owner-group -Zxz --build root "out/portiko_${version}-1_amd64.deb"
mv root/DEBIAN .
mv root/usr/share/doc/portiko/copyright DEBIAN/
for flavor in fedora suse el10; do
    rpmbuild -bb --define '_topdir /work/rpmbuild' --define '_buildhost portiko-builder' \
        --define "portiko_version $version" --define "flavor $flavor" /recipes/portiko.spec
done
cp rpmbuild/RPMS/x86_64/*.rpm out/
bash /recipes/appimage.sh "$version"

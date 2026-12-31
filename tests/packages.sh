#!/usr/bin/env bash
# Exercise real package managers in disposable containers. Never mount a home directory.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(awk -F'"' '/version:/ {print $2; exit}' package.blood)
assets=$(realpath "build/release/$version")
arch=$(uname -m)
case $arch in
    x86_64)
        deb_arch=amd64
        machine="Advanced Micro Devices X86-64"
        extra=("portiko-$version-1-x86_64.pkg.tar.zst" portiko-"$version"-1.{fedora,el10,suse}.x86_64.rpm
               "portiko-$version-linux-x86_64.tar.gz" "portiko-$version-linux-x86_64.tar.gz.sha256") ;;
    aarch64)
        deb_arch=arm64
        machine=AArch64
        extra=() ;;
    *) echo "Unsupported architecture: $arch" >&2; exit 1 ;;
esac
deb="portiko_${version}-1_${deb_arch}.deb"
image="$assets/portiko-$version-$arch.AppImage"
(
    cd "$assets"
    sha256sum -c SHA256SUMS
    diff -u <(printf '%s\n' "$deb" "${image##*/}" "${extra[@]}" | sort) <(awk '{print $2}' SHA256SUMS | sort)
)
license_sha=$(sha256sum LICENSE | cut -d' ' -f1)
mkdir -p build/package-tests

check_image() {
    local image=$1 format=$2 name=$3
    echo "Testing $name"
    docker run --rm -v "$assets:/pkg:ro" -e "format=$format" -e "version=$version" -e "license_sha=$license_sha" \
        "$image" bash -ec '
        case $format in
            deb)
                test "$(dpkg-deb -f /pkg/*.deb Architecture)" = "$(dpkg --print-architecture)"
                apt-get update -qq
                DEBIAN_FRONTEND=noninteractive apt-get install --no-install-recommends -y /pkg/*.deb ;;
            arch)
                pacman -Syu --noconfirm
                pacman -U --noconfirm /pkg/*.pkg.tar.zst ;;
            suse)
                zypper -n --gpg-auto-import-keys install --no-recommends --allow-unsigned-rpm /pkg/*.suse.*.rpm ;;
            fedora|el10)
                dnf -y --setopt=install_weak_deps=False install /pkg/*.$format.*.rpm ;;
        esac
        set -x
        test "$(portiko --version)" = "Portiko $version"
        test "$(bloodfile --version)" = "Portiko $version"
        test ! -e /usr/lib/bloodfile/setup-ai
        test ! -e /usr/lib/bloodfile/bootstrap.py
        test -f /usr/share/applications/bloodfile.desktop
        icons=/usr/share/icons/hicolor
        test "$icons/scalable/apps/bloodfile.svg" -ef "$icons/scalable/apps/portiko.svg"
        test "$icons/32x32/apps/bloodfile.png" -ef "$icons/32x32/apps/portiko.png"
        test -d /usr/lib/bloodfile/plugins
        echo "$license_sha  /usr/share/licenses/portiko/LICENSE" | sha256sum -c -
        # Minimal images can exclude documentation while retaining licenses.
        if test -f /usr/share/doc/portiko/README.md; then
            test /usr/share/doc/portiko/LICENSE -ef /usr/share/licenses/portiko/LICENSE
        fi
        case $format in
            deb) grep -Fxq "License: GPL-3.0-only" /usr/share/doc/portiko/copyright ;;
            arch) LC_ALL=C pacman -Qi portiko | grep -Eq "^Licenses +: GPL-3.0-only$" ;;
            *) test "$(rpm -q --qf "%{LICENSE}" portiko)" = GPL-3.0-only ;;
        esac
        mkdir /tmp/smoke
        touch /tmp/smoke/check.txt
        portiko --scan /tmp/smoke | grep -aFq check.txt
        if [[ $format != el10 ]]; then python3 -c "import PIL.Image"; fi
        export QT_QPA_PLATFORM=offscreen
        status=0
        timeout 3 portiko /tmp/smoke || status=$?
        test "$status" = 124
        case $format in
            deb) dpkg -r portiko ;;
            arch) pacman --noconfirm -R portiko ;;
            *) rpm -e portiko ;;
        esac
        test ! -e /usr/bin/portiko
        test ! -e /usr/lib/bloodfile/bloodfile
        test ! -e /usr/share/licenses/portiko/LICENSE
    ' >"build/package-tests/$name.log" 2>&1
}
declare -A jobs=()
while read -r distro format name; do
    if [[ $arch == aarch64 && $format != deb ]]; then continue; fi
    check_image "$distro" "$format" "$name" &
    jobs[$name]=$!
done <<'MATRIX'
debian:bookworm-slim deb debian12
debian:trixie-slim deb debian13
ubuntu:24.04 deb ubuntu24
ubuntu:26.04 deb ubuntu26
archlinux:base arch arch
registry.fedoraproject.org/fedora:44 fedora fedora44
registry.opensuse.org/opensuse/tumbleweed:latest suse tumbleweed
quay.io/rockylinux/rockylinux:10 el10 rocky10
MATRIX
failed=0
for name in "${!jobs[@]}"; do
    if wait "${jobs[$name]}"; then
        echo "$name passed"
    else
        echo "$name failed. See build/package-tests/$name.log" >&2
        tail -40 "build/package-tests/$name.log" >&2
        failed=1
    fi
done
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
[[ $("$image" --appimage-extract-and-run --version) == "Portiko $version" ]]
(cd "$work" && "$image" --appimage-extract >/dev/null)
test ! -e "$work/squashfs-root/usr/lib/bloodfile/qt/lib/libQt6Network.so.6"
test ! -e "$work/squashfs-root/usr/lib/bloodfile/setup-ai"
cmp LICENSE "$work/squashfs-root/usr/share/licenses/portiko/LICENSE"
for binary in "$image" "$work/squashfs-root/usr/lib/bloodfile/"{bloodfile,libbloodfile-qt.so,plugins/inspectors/markdown}; do
    LC_ALL=C readelf -h "$binary" | grep -F "Machine:" | grep -F "$machine"
done
PORTIKO_TEST_BIN="$work/squashfs-root/AppRun" bash tests/ui.sh
if [[ $arch == aarch64 ]]; then exit "$failed"; fi
archive="$assets/portiko-$version-linux-x86_64.tar.gz"
bash tests/install.sh "$archive"
tar -C "$work" -xzf "$archive"
cmp LICENSE "$work/portiko-$version-linux-x86_64/LICENSE"
PORTIKO_TEST_BIN="$work/portiko-$version-linux-x86_64/build/bloodfile" bash tests/ui.sh
exit "$failed"

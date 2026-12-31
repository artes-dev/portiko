#!/usr/bin/env bash
# Exercise real package managers in disposable containers. Never mount a home directory.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(awk -F'"' '/version:/ {print $2; exit}' package.blood)
assets=$(realpath "build/release/$version")
(cd "$assets" && sha256sum -c SHA256SUMS)
license_sha=$(sha256sum LICENSE | cut -d' ' -f1)
mkdir -p build/package-tests

check_image() {
    local image=$1 format=$2 name=$3
    echo "Testing $name"
    docker run --rm -v "$assets:/pkg:ro" -e "format=$format" -e "version=$version" -e "license_sha=$license_sha" \
        "$image" bash -ec '
        case $format in
            deb)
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
        test -x /usr/lib/bloodfile/setup-ai
        test -f /usr/share/applications/bloodfile.desktop
        test -f /usr/share/icons/hicolor/scalable/apps/portiko.svg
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
while read -r image format name; do
    check_image "$image" "$format" "$name" &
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
        failed=1
    fi
done
work=$(mktemp -d)
trap 'rm -r -- "$work"' EXIT
image="$assets/portiko-$version-x86_64.AppImage"
[[ $("$image" --appimage-extract-and-run --version) == "Portiko $version" ]]
(cd "$work" && "$image" --appimage-extract >/dev/null)
cmp LICENSE "$work/squashfs-root/usr/share/licenses/portiko/LICENSE"
PORTIKO_TEST_BIN="$work/squashfs-root/AppRun" bash tests/ui.sh
archive="$assets/portiko-$version-linux-x86_64.tar.gz"
bash tests/install.sh "$archive"
tar -C "$work" -xzf "$archive"
cmp LICENSE "$work/portiko-$version-linux-x86_64/LICENSE"
PORTIKO_TEST_BIN="$work/portiko-$version-linux-x86_64/build/bloodfile" bash tests/ui.sh
exit "$failed"

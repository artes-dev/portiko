#!/usr/bin/env bash
# Build natively. Both architectures use the same source bundle and Qt baseline.
set -euo pipefail
umask 022
cd "$(dirname "$0")/.."
arch=$(uname -m)
case $arch in
    x86_64)
        runtime_id=657374641
        runtime_sha=617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46 ;;
    aarch64)
        runtime_id=657373827
        runtime_sha=9a72a744d221576c9347ec074243acc5c3c7568896b12714e0e82e9f0bf47900 ;;
    *) echo "Unsupported Linux architecture: $arch" >&2; exit 1 ;;
esac
version=$(awk -F'"' '/version:/ {print $2; exit}' package.blood)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="portiko-$version-linux-$arch"
mkdir -p build
stage=$(mktemp -d "$PWD/build/pkg-XXXXXXXX")
trap 'rm -r -- "$stage"' EXIT
mkdir "$stage/out"
docker build -t portiko-builder:bookworm - <packaging/debian.Dockerfile
PORTIKO_QT_IMAGE=portiko-builder:bookworm bash scripts/package.sh
tar -xzf "build/$name.tar.gz" -C "$stage"
(
    cd "$stage/$name"
    [[ $(build/bloodfile --version) == "Portiko $version" ]]
    DESTDIR="$stage/root" bash scripts/install-files.sh /usr
    doc="$stage/root/usr/share/doc/portiko"
    install -Dm644 -t "$doc" README.md INSTALL.md EXTENSIONS.md
    ln -s ../../licenses/portiko/LICENSE "$doc/LICENSE"
    cp -R docs notices assets "$doc/"
)
if [[ $arch == x86_64 ]]; then
    cp "build/$name.tar.gz" "build/$name.tar.gz.sha256" "$stage/out/"
    # Arch packaging runs unprivileged, without access to host configuration.
    docker build -t portiko-builder:arch - <packaging/arch.Dockerfile
    mkdir "$stage/arch"
    tar -C "$stage/root" -cf "$stage/arch/payload.tar" usr
    digest=$(sha256sum "$stage/arch/payload.tar" | cut -d' ' -f1)
    sed -e "s/@VERSION@/$version/" -e "s/@DIGEST@/$digest/" packaging/PKGBUILD >"$stage/arch/PKGBUILD"
    docker run --rm --network none -v "$stage/arch:/input:ro" -w /home/builder \
        -e 'PACKAGER=Portiko maintainers <artes-dev@users.noreply.github.com>' portiko-builder:arch bash -ec '
            cp /input/* .
            makepkg --nodeps --noconfirm >&2
            cat portiko-*.pkg.tar.zst
        ' >"$stage/out/portiko-$version-1-x86_64.pkg.tar.zst"
fi

# Pin the AppImage runtime by immutable release asset ID and verify before use.
fetch() {
    curl -fsSL --proto '=https' --proto-redir '=https' --retry 3 \
        -H 'Accept: application/octet-stream' "$1" -o "$stage/$2"
    echo "$3  $stage/$2" | sha256sum -c -
}
fetch "https://api.github.com/repos/AppImage/type2-runtime/releases/assets/$runtime_id" runtime "$runtime_sha"
fetch https://raw.githubusercontent.com/AppImage/type2-runtime/fedfad51acc2860b2916a1eef32ba4a500ff31ef/LICENSE \
    runtime-LICENSE aa154fc9070614bbe7921f89db11efd1dba7a1f3a41685958110e2230f9c0ca1

docker run --rm --network none --user "$(id -u):$(id -g)" -e HOME=/work \
    -v "$stage:/work" -v "$PWD/packaging:/recipes:ro" -w /work \
    portiko-builder:bookworm bash /recipes/packages.sh "$version" "$arch"
(
    cd "$stage/out"
    sha256sum portiko* > SHA256SUMS
    sha256sum -c SHA256SUMS
)
mkdir -p "build/release/$version"
cp "$stage/out/"* "build/release/$version/"
echo "Release artifacts are in build/release/$version/"

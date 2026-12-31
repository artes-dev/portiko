#!/usr/bin/env bash
# Produce a distro-native release archive without redistributing model weights.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(awk -F'"' '/version:/ {print $2; exit}' package.blood)
name="portiko-$version-linux-$(uname -m)"
stage=$(mktemp -d)
trap 'rm -r -- "$stage"' EXIT
mkdir -p "$stage/$name"/{build,scripts}
# Build a fresh release in isolation so a developer's native-CPU binaries
# cannot accidentally be included in the portable archive.
mkdir -p "$stage/src/plugins"
cp ./*.blood Makefile "$stage/src/"
cp -R native assets "$stage/src/"
cp -R plugins/markdown plugins/bundled 'plugins/Storage breakdown' 'plugins/Storage breakdown.json' "$stage/src/plugins/"
cp -R scripts "$stage/src/"
ccpath=$(python3 scripts/bootstrap.py --compiler)
PATH="$(dirname "$ccpath"):$PATH"
export PATH BLOOD_CPU=generic
if [[ -n ${PORTIKO_QT_IMAGE:-} ]]; then
    # Keep the compiler and its cache on the host. Build the Qt library against
    # the release baseline so a rolling-release host doesn't raise the minimum Qt.
    make -C "$stage/src" -j2 build/portiko bundled
    docker run --rm --network none --user "$(id -u):$(id -g)" \
        -v "$stage/src:/work" -w /work "$PORTIKO_QT_IMAGE" make build/libbloodfile-qt.so
else
    make -C "$stage/src" -j2 all
fi
toolchain=$(dirname "$(realpath "$ccpath")")
install -Dm644 -t "$stage/$name/notices/blood" "$toolchain"/{LICENSE,THIRD-PARTY-NOTICES.md,UNICODE-LICENSE.txt}
(
    cd "$stage/src/build"
    cp -R bloodfile libbloodfile-qt.so plugins setup-ai bootstrap.py "$stage/$name/build/"
)
cp -R assets "$stage/$name/"
install -Dm755 plugins/digest.py "$stage/$name/plugins/digest.py"
install -Dm644 plugins/digest.py.json "$stage/$name/plugins/digest.py.json"
cp scripts/install-files.sh "$stage/$name/scripts/"
cp install.sh bloodfile.desktop README.md INSTALL.md EXTENSIONS.md "$stage/$name/"
install -Dm644 docs/guide.md "$stage/$name/docs/guide.md"
install -Dm644 -t "$stage/$name/docs/benchmarks" docs/benchmarks/{desktop.svg,results.md,samples.csv,environment.json}
install -Dm644 -t "$stage/$name/docs/benchmarks/comparison" docs/benchmarks/comparison/{results.md,samples.csv,environment.json}
install -Dm644 -t "$stage/$name/docs/screenshots" docs/screenshots/{graphite,porcelain,archive-inspector,duplicate-finder}.png
if [[ -f LICENSE ]]; then cp LICENSE "$stage/$name/"; fi
mkdir -p build
tar -C "$stage" -czf "build/$name.tar.gz" "$name"
(cd build && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
echo "Created build/$name.tar.gz and checksum"

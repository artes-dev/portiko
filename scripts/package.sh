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
PATH="$(dirname "$ccpath"):$PATH" BLOOD_CPU=generic make -C "$stage/src" -j2 all
(
    cd "$stage/src/build"
    cp -R bloodfile libbloodfile-qt.so plugins setup-ai bootstrap.py "$stage/$name/build/"
)
cp -R assets "$stage/$name/"
install -Dm755 plugins/digest.py "$stage/$name/plugins/digest.py"
install -Dm644 plugins/digest.py.json "$stage/$name/plugins/digest.py.json"
cp scripts/install-files.sh "$stage/$name/scripts/"
cp install.sh bloodfile.desktop README.md INSTALL.md "$stage/$name/"
for doc in EXTENSIONS.md LICENSE; do
    if [[ -f "$doc" ]]; then cp "$doc" "$stage/$name/"; fi
done
mkdir -p build
tar -C "$stage" -czf "build/$name.tar.gz" "$name"
(cd build && sha256sum "$name.tar.gz" > "$name.tar.gz.sha256")
echo "Created build/$name.tar.gz and checksum"

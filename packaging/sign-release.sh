#!/usr/bin/env bash
# Run from the tagged repository with an isolated GNUPGHOME containing the signing subkey.
set -euo pipefail
export LC_ALL=C
: "${GNUPGHOME:?Use a dedicated signing keyring}"
version=${1:?Expected VERSION COMMIT PACKAGES OUTPUT}
commit=${2:?}
packages=$(realpath -e "${3:?}")
out=$(realpath -m "${4:?}")
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $commit =~ ^[0-9a-f]{40}$ ]]
ref="refs/tags/$version"
[[ $(git rev-parse --verify "$ref^{commit}") == "$commit" ]]
tag=$(git rev-parse --verify "$ref")
root=$(git rev-parse --show-toplevel)

key=$(realpath "$(dirname "$0")/portiko-release.asc")
primary=$(gpg --batch --with-colons --show-keys "$key" | awk -F: '$1=="fpr" && !seen++ {print $10}')
[[ $primary =~ ^[0-9A-F]{40}$ ]]
# Refuse to use a keyring that contains the certification key.
gpg --batch --with-colons --list-secret-keys "$primary" |
    awk -F: '$1=="sec" && $15=="#" {stub=1} $1=="ssb" && $15=="+" {subkey=1}
             END {exit !(stub && subkey)}'

cd "$packages"
shopt -s dotglob nullglob
assets=(
    portiko-"$version"-1-x86_64.pkg.tar.zst
    portiko-"$version"-1.{el10,fedora,suse}.x86_64.rpm
    portiko-"$version"-{aarch64,x86_64}.AppImage
    portiko-"$version"-linux-x86_64.tar.gz{,.sha256}
    portiko_"$version"-1_{amd64,arm64}.deb
)
files=(LICENSE SHA256SUMS "${assets[@]}")
actual=(*)
[[ ${#actual[@]} -eq ${#files[@]} ]]
for file in "${files[@]}"; do
    [[ -f $file && ! -L $file && -s $file ]] || { echo "Invalid release file: $file" >&2; exit 1; }
done
git -C "$root" show "$commit:LICENSE" | cmp - LICENSE
# Compare against a newly computed list. Never interpret build output as paths to sign.
sha256sum portiko* | cmp - SHA256SUMS
sha256sum portiko-*.tar.gz | cmp - portiko-*.tar.gz.sha256

mkdir "$out"
work=$(mktemp -d)
trap 'rm -r -- "${work:?}"' EXIT
cp "$key" "$out/portiko-release.asc"
gpg --batch --dearmor --output "$work/public.gpg" "$key"
sign=(gpg --batch --pinentry-mode error --local-user "$primary" --digest-algo SHA512)
verify=(gpgv --keyring "$work/public.gpg")
for file in "${files[@]}"; do
    "${sign[@]}" --output "$out/$file.sig" --detach-sign "$file"
    "${verify[@]}" "$out/$file.sig" "$file"
done
{
    echo "Portiko $version"
    echo "https://github.com/artes-dev/portiko/releases/tag/$version"
    echo "Git ref: $ref"
    echo "Git object: $tag"
    echo "Commit: $commit"
    echo "OpenPGP fingerprint: $primary"
    echo
    echo "SHA-256"
    sha256sum LICENSE SHA256SUMS
    cat SHA256SUMS
} >"$work/manifest"
"${sign[@]}" --output "$out/RELEASE.asc" --clearsign "$work/manifest"
"${verify[@]}" --output "$work/verified" "$out/RELEASE.asc"
cmp "$work/manifest" "$work/verified"

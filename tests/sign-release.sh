#!/usr/bin/env bash
# Exercise the signing boundary without any release credentials or network access.
set -euo pipefail
export LC_ALL=C
umask 077
work=$(mktemp -d)
cleanup() {
    for home in "$work/primary" "$work/signer"; do
        GNUPGHOME=$home gpgconf --kill all || true
    done
    rm -r -- "${work:?}"
}
trap cleanup EXIT
cp packaging/sign-release.sh "$work/"
cd "$work"
mkdir primary signer packages
git init -q
echo 'License fixture' >LICENSE
git add LICENSE
git -c user.name=Test -c user.email=test@example.org commit -qm fixture --no-gpg-sign
git -c user.name=Test -c user.email=test@example.org tag -a 1.2.3 --no-sign -m fixture
commit=$(git rev-parse HEAD)
cp LICENSE packages/
(
    cd packages
    for f in portiko-1.2.3-1-x86_64.pkg.tar.zst portiko-1.2.3-1.{fedora,el10,suse}.x86_64.rpm \
        portiko-1.2.3-{aarch64,x86_64}.AppImage portiko-1.2.3-linux-x86_64.tar.gz \
        portiko_1.2.3-1_{amd64,arm64}.deb; do
        echo "$f" >"$f"
    done
    sha256sum portiko-*.tar.gz >portiko-1.2.3-linux-x86_64.tar.gz.sha256
    sha256sum portiko* >SHA256SUMS
)
export GNUPGHOME="$work/primary"
gen=(gpg --batch --pinentry-mode loopback --passphrase '')
"${gen[@]}" --quick-gen-key 'Portiko test key' ed25519 cert 1d
fpr=$(gpg --with-colons --list-keys | awk -F: '$1=="fpr" {print $10}')
"${gen[@]}" --quick-add-key "$fpr" ed25519 sign 1d
gpg --armor --export "$fpr" >portiko-release.asc
reject() {
    if bash sign-release.sh 1.2.3 "$1" packages rejected; then
        echo "Unexpectedly signed $2" >&2
        exit 1
    fi
    test ! -e rejected
}
reject "$commit" 'with a primary key'
gpg --armor --export-secret-subkeys "$fpr" | GNUPGHOME="$work/signer" gpg --batch --import
export GNUPGHOME="$work/signer"
reject 0000000000000000000000000000000000000000 'a different commit'
touch packages/unexpected
reject "$commit" 'an extra file'
mv packages/unexpected .
bash sign-release.sh 1.2.3 "$commit" packages signatures
gpg --dearmor --output public.gpg signatures/portiko-release.asc
verify=(gpgv --keyring "$work/public.gpg")
"${verify[@]}" --output manifest signatures/RELEASE.asc
grep -Fx "Commit: $commit" manifest
grep -Fx "Git object: $(git rev-parse refs/tags/1.2.3)" manifest
(cd packages && sha256sum -c --strict < <(sed '1,/^SHA-256$/d' ../manifest))
for file in packages/*; do
    "${verify[@]}" "signatures/${file##*/}.sig" "$file"
done
file=portiko_1.2.3-1_arm64.deb
echo changed >>"packages/$file"
if "${verify[@]}" "signatures/$file.sig" "packages/$file" 2>/dev/null; then exit 1; fi
reject "$commit" 'a package with a stale checksum'
echo 'Release signing checks passed.'

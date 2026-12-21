#!/bin/sh
# Sets the AUR package (tools/packaging/aur/PKGBUILD) to a published release: the version, pkgrel 1 and the checksums of the
# release's Linux archives, downloaded from GitHub; then writes .SRCINFO next to it. Needs gh and makepkg.
#   tools/aur_update.sh 2.1.0
set -e
VERSION="${1:?usage: tools/aur_update.sh VERSION}"
cd "$(dirname "$0")/.."
AUR=tools/packaging/aur
WORK=$(mktemp -d)
trap 'rm -r "$WORK"' EXIT
gh release download "v$VERSION" -R archfrog/Blite -D "$WORK" -p "blite-$VERSION-linux-x64.tar.gz" -p "blite-$VERSION-linux-arm64.tar.gz"
x64=$(sha256sum "$WORK/blite-$VERSION-linux-x64.tar.gz" | cut -d' ' -f1)
arm64=$(sha256sum "$WORK/blite-$VERSION-linux-arm64.tar.gz" | cut -d' ' -f1)
sed -i -e "s/^pkgver=.*/pkgver=$VERSION/" -e "s/^pkgrel=.*/pkgrel=1/" \
    -e "s/^sha256sums_x86_64=.*/sha256sums_x86_64=('$x64')/" -e "s/^sha256sums_aarch64=.*/sha256sums_aarch64=('$arm64')/" \
    "$AUR/PKGBUILD"
(cd "$AUR" && makepkg --printsrcinfo > .SRCINFO)
echo "$AUR/PKGBUILD and .SRCINFO are now for Blite $VERSION"

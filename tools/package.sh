#!/bin/sh
# Packages the release builds in dist/ (from "make release") as archives in
# dist/packages: a .tar.gz for each Linux build and a .zip for each Windows
# build, each holding the executable, nano-syntax, more-syntax, README.md, LICENSE
# and CHANGELOG.md.
#   tools/package.sh 1.6.1
set -e
VERSION="${1:?usage: tools/package.sh VERSION}"
cd "$(dirname "$0")/.."
OUT=dist/packages
rm -rf "$OUT"
mkdir -p "$OUT"
for target in linux-x64 linux-arm64 win-x64 win-arm64; do
    name="blite-$VERSION-$target"
    folder="$OUT/$name"
    mkdir -p "$folder"
    case "$target" in
        win-*) cp "dist/blite-$target.exe" "$folder/blite.exe" ;;
        *)     cp "dist/blite-$target" "$folder/blite"; chmod 755 "$folder/blite" ;;
    esac
    cp -r nano-syntax more-syntax README.md LICENSE CHANGELOG.md "$folder/"
    case "$target" in
        win-*) (cd "$OUT" && zip -qr "$name.zip" "$name") ;;
        *)     tar -C "$OUT" -czf "$OUT/$name.tar.gz" "$name" ;;
    esac
    rm -rf "$folder"
done
ls -l "$OUT"

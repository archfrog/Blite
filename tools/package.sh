#!/bin/sh
# Packages the release builds in dist/ (from "make release") as archives in
# dist/packages: a .tar.gz for each Linux build and a .zip for each Windows
# build, each holding the executable, README.md, LICENSE,
# LICENSE-SYNTAXES.md and CHANGELOG.md, with no folder around them (Mikael's
# choice: easier to unpack where they are wanted).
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
    cp README.md LICENSE LICENSE-SYNTAXES.md CHANGELOG.md "$folder/"
    (cd "$folder" && chmod 644 README.md LICENSE LICENSE-SYNTAXES.md CHANGELOG.md)
    case "$target" in
        win-*) (cd "$folder" && zip -q "../$name.zip" blite.exe README.md LICENSE LICENSE-SYNTAXES.md CHANGELOG.md) ;;
        *)     tar -C "$folder" -czf "$OUT/$name.tar.gz" blite README.md LICENSE LICENSE-SYNTAXES.md CHANGELOG.md ;;
    esac
    rm -rf "$folder"
done
ls -l "$OUT"

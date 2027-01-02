#!/bin/sh
# Makes .deb and .rpm packages of the Linux release builds in dist/ (from "make release"), for x64 and ARM64.
# Needs dpkg-deb and rpmbuild (on Debian and Ubuntu: the packages dpkg and rpm).
#   tools/linux_packages.sh VERSION [FOLDER]     the packages go to FOLDER, default dist/packages
set -eu
VERSION="${1:?usage: tools/linux_packages.sh VERSION [FOLDER]}"
OUT="${2:-dist/packages}"
cd "$(dirname "$0")/.."
for tool in dpkg-deb rpmbuild; do
    if ! command -v "$tool" > /dev/null; then
        echo "tools/linux_packages.sh: $tool is not installed" >&2
        exit 1
    fi
done
mkdir -p "$OUT"
OUT="$(cd "$OUT" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -r "$WORK"' EXIT

# install_files TARGET FOLDER: the files that both kinds of package have, as they are installed.
install_files()
{
    install -D -m 755 "dist/blite-$1" "$2/usr/bin/blite"
    for file in README.md CHANGELOG.md LICENSE-SYNTAXES.md LICENSE; do
        install -D -m 644 "$file" "$2/usr/share/doc/blite/$file"
    done
}

# make_deb TARGET ARCHITECTURE
make_deb()
{
    root="$WORK/deb-$2"
    install_files "$1" "$root"
    install -m 644 tools/packaging/copyright "$root/usr/share/doc/blite/copyright"
    size="$(du -k -s "$root/usr" | cut -f 1)"
    mkdir "$root/DEBIAN"
    cat > "$root/DEBIAN/control" <<CONTROL
Package: blite
Version: $VERSION
Architecture: $2
Maintainer: Mikael Egevig <archfrog@users.noreply.github.com>
Installed-Size: $size
Suggests: wl-clipboard | xclip
Section: editors
Priority: optional
Homepage: https://brief-editor.org
Description: supercharged, portable BRIEF-style console editor in a single file
 Blite is a supercharged, portable BRIEF-style console editor in a single
 file. It uses the keymap and behavior of BRIEF 3.1, the DOS programmer's
 editor, and has multiple buffers, tiled windows, UTF-8, syntax coloring for
 more than 120 languages and sessions.
 .
 Copying to and pasting from other programs needs wl-clipboard (Wayland) or
 xclip (X11).
CONTROL
    (cd "$root" && find usr -type f -exec md5sum {} + > DEBIAN/md5sums)
    find "$root" -type d -exec chmod 755 {} +
    chmod 644 "$root/DEBIAN/control" "$root/DEBIAN/md5sums"
    # xz, as older versions of Debian cannot read zstd
    dpkg-deb --root-owner-group -Zxz --build "$root" "$OUT/blite_${VERSION}_$2.deb" > /dev/null
}

# make_rpm TARGET ARCHITECTURE
make_rpm()
{
    root="$WORK/rpm-$2"
    install_files "$1" "$root"
    # format 4, as only the newest versions of rpm can read format 6
    rpmbuild -bb --quiet --target "$2-linux" --define "_topdir $WORK/rpmbuild-$2" --define "_rpmdir $OUT" \
        --define "_rpmformat 4" \
        --define "_rpmfilename %{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}.rpm" --define "blite_version $VERSION" \
        --define "blite_files $root" tools/packaging/blite.spec
}

make_deb linux-x64 amd64
make_deb linux-arm64 arm64
make_rpm linux-x64 x86_64
make_rpm linux-arm64 aarch64
ls -l "$OUT"

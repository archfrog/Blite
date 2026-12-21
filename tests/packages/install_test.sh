#!/bin/sh
# Installs, runs and removes the .deb and .rpm packages in clean Debian, Ubuntu, Fedora and openSUSE containers (needs Docker).
#   tests/packages/install_test.sh FOLDER DEB_ARCHITECTURE RPM_ARCHITECTURE     such as dist/packages amd64 x86_64
set -eu
FOLDER="$(cd "${1:?usage: install_test.sh FOLDER DEB_ARCHITECTURE RPM_ARCHITECTURE}" && pwd)"
DEB="$(cd "$FOLDER" && ls blite_*_"$2".deb)"
RPM="$(cd "$FOLDER" && ls blite-*."$3".rpm)"
VERSION="$("$(dirname "$0")/../../tools/version.sh")"

# try_in IMAGE INSTALL REMOVE
# A distribution's download server can hang: 5 minutes at most, where 10 seconds is normal. (-ef: Fedora finds blite as
# /usr/sbin/blite, as /usr/sbin is a link to /usr/bin there.)
try_in()
{
    echo "== $1"
    timeout --kill-after=30 300 docker run --rm -v "$FOLDER:/packages:ro" "$1" sh -e -c "
        $2
        test -x /usr/bin/blite
        test \"\$(command -v blite)\" -ef /usr/bin/blite
        blite -v
        blite -v | grep -q -F '$VERSION'
        blite --check-syntax | grep ' 0 unusable'
        $3
        ! test -e /usr/bin/blite" || { echo "FAILED in $1 (124 is the time limit): $?"; exit 1; }
}

for image in debian:stable debian:oldstable ubuntu:latest; do
    try_in "$image" "apt-get install -y /packages/$DEB" "apt-get remove -y blite"
done
try_in fedora:latest "dnf install -y /packages/$RPM" "dnf remove -y blite"
# --no-remote: the package needs no others, so openSUSE's package lists need not be fetched.
try_in opensuse/leap:latest "zypper --non-interactive --no-remote install --allow-unsigned-rpm /packages/$RPM" \
    "zypper --non-interactive remove blite"
echo "ok packages"

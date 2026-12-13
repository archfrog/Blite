#!/bin/sh
# Prints the CHANGELOG.md section of one version (used for the GitHub release text).
#   tools/release_notes.sh 1.6.1
VERSION="${1:?usage: tools/release_notes.sh VERSION}"
cd "$(dirname "$0")/.."
awk -v heading="## $VERSION" '
    $0 == heading { printing = 1; next }
    printing && /^## / { exit }
    printing { print }
' CHANGELOG.md

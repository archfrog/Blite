#!/bin/sh
# Prints the CHANGELOG.md section of one version (used for the GitHub release text).
#   tools/release_notes.sh 1.6.1
# The section is the one whose "## " heading has the version as a word of its own, such as
# "## Blite 1.6.1 (2026.12.12) C99". Fails if there is no such section, so a release never gets empty notes.
# Wrapped lines are joined, as GitHub keeps the line breaks in a release text. Headings, list items, tables, indented code and
# fenced code stay on lines of their own.
VERSION="${1:?usage: tools/release_notes.sh VERSION}"
cd "$(dirname "$0")/.."
awk -v version="$VERSION" '
    /^## / {
        if (printing) { exit }
        for (i = 2; i <= NF; i++) { if ($i == version) { printing = 1; found = 1; next } }
    }
    !printing { next }
    /^[ ]*```/ { flush(); fenced = !fenced; print; next }
    fenced || /^[ \t]*$/ || /^#/ || /^[ ]*\|/ || (text == "" && /^    /) { flush(); print; next }
    /^[ ]*([-*+]|[0-9]+\.) / { flush(); text = $0; next }
    { line = $0; if (text != "") { sub(/^[ ]+/, "", line); text = text " " line } else { text = line } }
    function flush() { if (text != "") { print text; text = "" } }
    END { flush(); if (!found) { print "No \"## ... " version " ...\" section in CHANGELOG.md" > "/dev/stderr"; exit 1 } }
' CHANGELOG.md

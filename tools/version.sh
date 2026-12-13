#!/bin/sh
# Prints blite's version as defined in src/core/editor.h.
cd "$(dirname "$0")/.."
sed -n 's/^#define EDITOR_VERSION "\(.*\)"$/\1/p' src/core/editor.h

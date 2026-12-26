#!/bin/sh
# Checks the C regex engine against the results of .NET's engine:
# every pattern in patterns.txt (nano + built-in syntaxes) on every line of samples.txt.
#   tests/regex/run.sh .          (from the top of the repository)
# The program and its results are in a folder of their own (mktemp), so that two runs don't disturb each other; it is removed
# when the results are identical, and kept to look at when not.
set -e
SRC="$(cd "${1:?usage: run.sh path/to/repository}" && pwd)"
cd "$(dirname "$0")"
work=$(mktemp -d "${TMPDIR:-/tmp}/blite-regex-XXXXXX")
cc -std=c99 -O2 -I"$SRC/src" -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -o "$work/rxtest" rxtest.c \
   $(find "$SRC/src" -name '*.c' ! -name main.c) -lm
"$work/rxtest" patterns.txt samples.txt "$work/rx.out"
if cmp -s expected.out "$work/rx.out"; then
    echo "identical to .NET ($(wc -l < expected.out) result lines)"
    rm -r "$work"
else
    echo "DIFFERENT: diff $PWD/expected.out $work/rx.out"; exit 1
fi

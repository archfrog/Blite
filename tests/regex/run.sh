#!/bin/sh
# Checks the C regex engine against the results of .NET's engine:
# every pattern in patterns.txt (nano + built-in syntaxes) on every line of samples.txt.
#   tests/regex/run.sh .          (from the top of the repository)
set -e
SRC="$(cd "${1:?usage: run.sh path/to/repository}" && pwd)"
cd "$(dirname "$0")"
cc -std=c99 -O2 -I"$SRC/src" -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE -o /tmp/blite-rxtest rxtest.c \
   $(find "$SRC/src" -name '*.c' ! -name main.c) -lm
/tmp/blite-rxtest patterns.txt samples.txt /tmp/blite-rx.out
if cmp -s expected.out /tmp/blite-rx.out; then
    echo "identical to .NET ($(wc -l < expected.out) result lines)"
else
    echo "DIFFERENT: diff expected.out /tmp/blite-rx.out"; exit 1
fi

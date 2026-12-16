#!/usr/bin/bash
# This tiny Bash script strips and compresses the Blite executables to make them very small.
# It exists as a separate step to not break GitHub CI builds.

# NOTE: UPX does not support Windows on ARM64 yet.
for binary in blite-linux-arm64 blite-linux-x64 blite-win-x64.exe; do
	llvm-strip dist/$binary
	upx -9 -q dist/$binary
done

#!/bin/sh
# Build with native GNU binutils or a matching CROSS_COMPILE prefix.
set -eu
cd "$(dirname "$0")"
case "${ARCH:-$(uname -m)}" in
    aarch64|arm64) target=aarch64 ;;
    x86_64|amd64)  target=x86_64 ;;
    *) echo 'asmfetch requires Linux on AArch64 or x86-64' >&2; exit 2 ;;
esac
tmp=$(mktemp -d ./build.XXXXXXXX)
trap 'rm -f "$tmp/main.o" "$tmp/asmfetch"; rmdir "$tmp"' EXIT
"${CROSS_COMPILE:-}as" --fatal-warnings -o "$tmp/main.o" "$target.s"
"${CROSS_COMPILE:-}ld" -s -static -pie --no-dynamic-linker -z noexecstack -T image.ld \
    -o "$tmp/asmfetch" "$tmp/main.o"
mv -f "$tmp/asmfetch" ./asmfetch
printf 'Built linux/asmfetch for %s\n' "$target"

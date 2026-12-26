#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build_libc.sh MUSL OUT [arm64|x86_64|i386]: compiles the musl files in musl-files.txt plus our glue into OUT/libc/*.o (freestanding).
# Env: JOBS (4). The musl tree comes from fetch.sh; nothing in it is modified (the generated bits/alltypes.h goes to OUT/libc/gen).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
M="$(cd "${1:?usage: build_libc.sh MUSL OUT [arm64|x86_64|i386]}" && pwd)"; OUT="${2:?usage: build_libc.sh MUSL OUT [arm64|x86_64|i386]}"
ARCH="${3:-arm64}"
case "$ARCH" in
	arm64) MUSL_ARCH=aarch64; TARGET=arm64-apple-macos11 ;;
	x86_64) MUSL_ARCH=x86_64; TARGET=x86_64-apple-macos10.12 ;;
	i386) MUSL_ARCH=i386; TARGET=i386-apple-macos10.6 ;;
	*) echo "build_libc.sh: bad arch $ARCH" >&2; exit 2 ;;
esac
G="$OUT/libc/gen"; O="$OUT/libc/obj"
mkdir -p "$G/bits" "$O"
sed -f "$M/tools/mkalltypes.sed" "$M/arch/$MUSL_ARCH/bits/alltypes.h.in" "$M/include/alltypes.h.in" > "$G/bits/alltypes.h"
CF=(-target "$TARGET" -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
	-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
	-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/$MUSL_ARCH" -I"$M/arch/generic" -I"$M/include")
# patches/*.patch change copies of single musl files (the fetched tree stays pristine); those copies are compiled in place of the originals
P="$G/patched"; mkdir -p "$P"
for pf in "$HERE"/patches/*.patch; do
	[ -e "$pf" ] || continue
	grep '^+++ b/' "$pf" | sed 's#^+++ b/##' | while read -r rel; do mkdir -p "$P/$(dirname "$rel")"; cp "$M/$rel" "$P/$rel"; done
	patch -s -p1 -d "$P" < "$pf"
done
{
	grep -v '^#' "$HERE/musl-files.txt" | while read -r rel; do if [ -e "$P/$rel" ]; then echo "$P/$rel"; else echo "$M/$rel"; fi; done
	if [ "$ARCH" = i386 ] || [ "$ARCH" = x86_64 ]; then
		echo "$M/src/math/__fpclassifyl.c"
		echo "$M/src/math/__signbitl.c"
	fi
	ls "$HERE"/glue/*.c
} > "$G/files.txt"
while read -r f; do [ -f "$f" ] || { echo "FAIL: missing source $f"; exit 1; }; done < "$G/files.txt"
# object names are unique by directory plus file name, so two sources named alike never overwrite each other
objname() { local n="${1#$M/}"; n="${n#$P/}"; n="${n#$HERE/}"; echo "$O/$(echo "${n%.c}" | tr '/' '_').o"; }
compile() { clang @"$G/cflags.rsp" -c "$1" -o "$(objname "$1")"; }
printf '%s\n' "${CF[@]}" > "$G/cflags.rsp"
export -f compile objname; export M HERE G O P
while read -r f; do objname "$f"; done < "$G/files.txt" > "$G/objs.txt" # the link takes exactly these, never leftovers of an older list
xargs -P "${JOBS:-4}" -I{} bash -c 'compile {}' < "$G/files.txt"
echo "libc: $(wc -l < "$G/files.txt") sources compiled"

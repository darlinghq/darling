#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# build_libc.sh MUSL OUT [arm64|x86_64|i386|ppc]: compiles the musl files in musl-files.txt plus our glue into OUT/libc/*.o (arm64, x86_64, i386 or ppc Darwin, freestanding).
# Env: ARCH (arm64|x86_64|i386|ppc, default arm64; the third argument wins over it), PPC_PREFIX (required for ARCH=ppc), JOBS (4). The musl tree comes from fetch.sh; nothing in it is modified (the generated bits/alltypes.h goes to OUT/libc/gen).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
M="$(cd "${1:?usage: build_libc.sh MUSL OUT}" && pwd)"; OUT="${2:?usage: build_libc.sh MUSL OUT}"
ARCH="${3:-${ARCH:-arm64}}"
G="$OUT/libc/gen"; O="$OUT/libc/obj"
mkdir -p "$G/bits" "$O"
case "$ARCH" in
arm64)
	CC=clang
	M_ARCH=aarch64
	CF=(-target arm64-apple-macos11 -O2 -funwind-tables -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/aarch64" -I"$M/arch/generic" -I"$M/include")
	;;
x86_64)
	CC=clang
	M_ARCH=x86_64
	CF=(-target x86_64-apple-macos10.12 -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/x86_64" -I"$M/arch/generic" -I"$M/include")
	;;
i386)
	CC=clang
	M_ARCH=i386
	CF=(-target i386-apple-macos10.6 -O2 -ffreestanding -fno-builtin -fno-stack-protector -fno-common -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -Wno-everything
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/i386" -I"$M/arch/generic" -I"$M/include")
	;;
ppc)
	: "${PPC_PREFIX:?PPC_PREFIX must be set for ARCH=ppc}"
	CC="$PPC_PREFIX/bin/powerpc-apple-darwin8-gcc"
	M_ARCH=powerpc
	# -fno-toplevel-reorder keeps weak_alias .set directives after their definitions for cctools as
	CF=(-O2 -mlong-double-64 -fPIC -fno-common -fno-stack-protector -fno-toplevel-reorder
		-ffreestanding -fno-builtin -std=c99 -nostdinc
		-D_XOPEN_SOURCE=700 -D__environ=environ -w
		-I"$HERE/shim" -I"$G" -I"$M/src/include" -I"$M/src/internal" -I"$M/arch/powerpc" -I"$M/arch/generic" -I"$M/include")
	;;
*) echo "FAIL: unsupported ARCH=$ARCH" >&2; exit 2 ;;
esac
sed -f "$M/tools/mkalltypes.sed" "$M/arch/$M_ARCH/bits/alltypes.h.in" "$M/include/alltypes.h.in" > "$G/bits/alltypes.h"
# patches/*.patch change copies of single musl files (the fetched tree stays pristine); those copies are compiled in place of the originals
P="$G/patched"; mkdir -p "$P"
for pf in "$HERE"/patches/*.patch; do
	[ -e "$pf" ] || continue
	grep '^+++ b/' "$pf" | sed 's#^+++ b/##' | while read -r rel; do mkdir -p "$P/$(dirname "$rel")"; cp "$M/$rel" "$P/$rel"; done
	patch -s -p1 -d "$P" < "$pf"
done
{
	grep -v '^#' "$HERE/musl-files.txt" | while read -r rel; do if [ -e "$P/$rel" ]; then echo "$P/$rel"; else echo "$M/$rel"; fi; done
	if [ "$ARCH" = arm64 ]; then
		grep -v '^#' "$HERE/musl-files-arm64.txt" | while read -r rel; do echo "$M/$rel"; done
	fi
	if [ "$ARCH" = i386 ] || [ "$ARCH" = x86_64 ]; then
		echo "$M/src/math/__fpclassifyl.c"
		echo "$M/src/math/__signbitl.c"
	fi
	# glue/math.c wraps the arm64-only libm set
	if [ "$ARCH" = arm64 ]; then ls "$HERE"/glue/*.c; else ls "$HERE"/glue/*.c | grep -v '/math\.c$'; fi
} > "$G/files.txt"
while read -r f; do [ -f "$f" ] || { echo "FAIL: missing source $f"; exit 1; }; done < "$G/files.txt"
# object names are unique by directory plus file name, so two sources named alike never overwrite each other
objname() { local n="${1#$M/}"; n="${n#$P/}"; n="${n#$HERE/}"; echo "$O/$(echo "${n%.c}" | tr '/' '_').o"; }
compile() { "$CC" @"$G/cflags.rsp" -c "$1" -o "$(objname "$1")"; }
printf '%s\n' "${CF[@]}" > "$G/cflags.rsp"
export -f compile objname; export CC M HERE G O P
while read -r f; do objname "$f"; done < "$G/files.txt" > "$G/objs.txt" # the link takes exactly these, never leftovers of an older list
xargs -P "${JOBS:-4}" -I{} bash -c 'compile {}' < "$G/files.txt"
echo "libc ($ARCH): $(wc -l < "$G/files.txt") sources compiled"

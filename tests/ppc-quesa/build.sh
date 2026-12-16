#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the Quesa tests for 32-bit PowerPC, linked with the installed Quesa.framework (a build with DARLING_PPC):
# quesa_load (Q3Initialize, objects, groups, references, Q3Exit) and quesa_render (a triangle drawn by Quesa's OpenGL
# renderer into a memory pixmap, whose pixels are checked).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run the outputs in the guest (DARLING_EMU_GUESTS has ppc); each prints a line for each check and PASS at the end, or SKIP
# (exit 77) when there is no OpenGL context to render in.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CFLAGS=(-O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -std=gnu11 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include"
	-I"$S/framework-include" -I"$S/src/external/Quesa/SDK/Includes/Quesa"
	-DQUESA_OS_MACINTOSH=1 -DQUESA_SUPPORT_QUICKTIME=0 -DTARGET_API_MAC_CARBON=1)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
link() {
	local name=$1 src=$2; shift 2
	"$T-gcc" "${CFLAGS[@]}" -c "$src" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/$name" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/$name.o" $HELPERS "$@" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
link quesa_load "$HERE/quesa_load.c" -framework Quesa
link quesa_render "$HERE/quesa_render.c" -framework Quesa

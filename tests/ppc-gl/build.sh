#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc-gl, a CGL and OpenGL program for 32-bit PowerPC (Mac OS X 10.5) that is linked with the ppc slice of
# OpenGL.framework (see cgl.c).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# The libraries are those of the installed system root (default /usr/local/libexec/darling).
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints a line for each check and "PASS",
# and exits with 0.
set -e
B=$(realpath "$1")
TOOLCHAIN=$2
T="$TOOLCHAIN/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$T-gcc" -std=gnu99 -O1 -Wno-deprecated -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$TOOLCHAIN/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$S/src/frameworks/OpenGL/include" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-idirafter "$S/framework-include" \
	-c "$HERE/cgl.c" -o "$W/cgl.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/cgl.o" $HELPERS -F"$ROOT/System/Library/Frameworks" -framework OpenGL -lSystem \
	"$("$T-gcc" -print-libgcc-file-name)"

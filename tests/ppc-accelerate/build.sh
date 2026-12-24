#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds, in <output directory>, ppc_accelerate (ppc_accelerate.c), a program for 32-bit PowerPC (Mac OS X 10.5) that
# loads the CoreAudio component, vecLib and Accelerate with dlopen(RTLD_NOW) and checks results of vecLib and vImage
# functions, linked with crt1.10.5.o and libSystem of the ppc slice.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_accelerate` prints a line for each check
# and PASS at the end.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
mkdir -p "$OUT"
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
"$T-gcc" -std=gnu99 -O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-c "$HERE/ppc_accelerate.c" -o "$W/ppc_accelerate.o"
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$LD" -arch ppc -macosx_version_min 10.5 -pagezero_size 0x10000 -syslibroot "$ROOT" -o "$OUT/ppc_accelerate" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/ppc_accelerate.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"

#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc_qdwcd (qdwcd.c): a world of the screen's depth copied to a window, for 32-bit PowerPC (Mac OS X 10.5).
#
#   build-qdwcd.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc, a window system in the environment): `darling shell <output>/ppc_qdwcd`.
# It prints a line for each failed check and PASS at the end.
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
CF=$B/src/external/corefoundation/ppc-mirror/corefoundation
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
FW=$ROOT/System/Library/Frameworks
CARBON=$FW/Carbon.framework/Versions/A/Carbon
QDLIB=$FW/ApplicationServices.framework/Versions/A/Frameworks/QD.framework/Versions/A/QD
CFLIB=$FW/CoreFoundation.framework/Versions/A/CoreFoundation
"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -I"$S/src/frameworks/ApplicationServices/QD/include" \
	-c "$HERE/qdwcd.c" -o "$W/qdwcd.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_qdwcd" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/qdwcd.o" $HELPERS "$QDLIB" "$CARBON" "$CFLIB" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

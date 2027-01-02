#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds crossipc.c, the Mach IPC checks between a 32-bit client and a 64-bit helper that the WebKit runner relies on,
# as ppc_crossipc (32-bit PowerPC, Mac OS X 10.5; skipped without a ppc toolchain), i386_crossipc and x86_64_crossipc.
#
#   build.sh <build directory> <ppc toolchain or -> <output directory> [<installed Darling root>]
#
# Run in the guest (DARLING_EMU_GUESTS has ppc for the first one):
#   darling shell <output>/ppc_crossipc <output>/x86_64_crossipc
#   darling shell <output>/i386_crossipc <output>/x86_64_crossipc
#   darling shell <output>/x86_64_crossipc <output>/x86_64_crossipc
# Each prints a line per check and "PASS, 0 failures" at the end.
set -e
B=$(realpath "$1")
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
ln -sf "$LD" "$W/ld"

if [ "$2" != "-" ]; then
	T="$2/bin/powerpc-apple-darwin8"
	HELPERS=""
	for f in saveFP restFP saveGPR restGPR; do
		"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
		HELPERS="$HELPERS $W/$f.o"
	done
	"$T-gcc" -std=gnu99 -O1 -Wall -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-c "$HERE/crossipc.c" -o "$W/crossipc.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_crossipc" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/crossipc.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
fi

clang -target i386-apple-macos10.13 -isysroot "$SDK" -B "$W" -Wall -Wl,-syslibroot,"$ROOT" -o "$OUT/i386_crossipc" "$HERE/crossipc.c"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -Wall -Wl,-syslibroot,"$ROOT" \
	-o "$OUT/x86_64_crossipc" "$HERE/crossipc.c"

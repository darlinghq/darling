#!/bin/bash
# Copyright (C) 2026 Darling contributors
#
# Builds ppc_m68k, a program for 32-bit PowerPC (Mac OS X 10.5) that runs hand-encoded 68k code through the engine
# (libdarling-m68k.so) and the host-library bridge of mldr. It is linked with the ppc slice of libdarling-m68k.dylib
# (src/native), as tests/ppc-hostlibs/build.sh links the host-library tests.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root> [<test name, default m68k_hostlib>]]
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints PASS and exits with 0. The install
# must have libdarling-m68k.so next to libdarling-ppc.so (libexec/darling/lib), which mldr's host dlopen finds by the file
# name (src/startup/mldr/elfcalls/dlopen_host.c).
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
SRC=${5:-m68k_hostlib}
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
"$T-gcc" -std=gnu11 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/src/startup/mldr/emu/m68k" -c "$HERE/$SRC.c" -o "$W/$SRC.o"
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=""
for a in "$(uname -m)" aarch64 x86_64; do
	c="$B/src/external/cctools-port/cctools/ld64/src/$a-apple-darwin20-ld"
	if [ -x "$c" ]; then
		LD="$c"
		break
	fi
done
if [ -z "$LD" ]; then
	echo "build.sh: ld64 not found in $B/src/external/cctools-port/cctools/ld64/src" >&2
	exit 1
fi
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/$SRC.o" $HELPERS "$ROOT/usr/lib/native/libdarling-m68k.dylib" -lSystem "$("$T-gcc" -print-libgcc-file-name)"

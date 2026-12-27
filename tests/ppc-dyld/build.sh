#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the test of relocated PowerPC instructions: libtextreloc.dylib, whose code carries the addresses of its data
# (-mdynamic-no-pic), and ppc_textreloc, which loads it with dlopen().
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# In the guest: <output directory>/ppc_textreloc <output directory>/libtextreloc.dylib prints PASS lines and exits with 0.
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
CFLAGS=(-std=gnu99 -O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include")
HELPERS=()
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS+=("$W/$f.o")
done
link() {
	"$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" -arch ppc -macosx_version_min 10.5 \
		-syslibroot "$ROOT" "$@" "${HELPERS[@]}" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
"$T-gcc" "${CFLAGS[@]}" -mdynamic-no-pic -c "$HERE/textreloc.c" -o "$W/textreloc.o"
link -dylib -read_only_relocs suppress -install_name @rpath/libtextreloc.dylib -o "$OUT/libtextreloc.dylib" "$W/textreloc.o"
python3 -I "$HERE/add_relocations.py" "$W/textreloc.o" "$OUT/libtextreloc.dylib"
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/textreloc_main.c" -o "$W/main.o"
link -o "$OUT/ppc_textreloc" "$B/src/external/csu/ppc/crt1.10.5.o" "$W/main.o"

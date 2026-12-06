#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the C++ runtime of the ppc slice for 32-bit PowerPC (Mac OS X 10.5): ppc_cxx (cxx.cpp) is C++
# code linked with the slice's libc++ (/usr/lib/libc++.1.dylib, which re-exports libc++abi), compiled with the GCC
# cross toolchain against the tree's libc++ headers as the ppc C++ code of the tree is; ppc_icu (icu.c) calls ICU,
# C++ code that runs on that libc++, through its C interface.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_cxx` and `darling shell
# <output>/ppc_icu` print a line for each check and a PASS line at the end.
#
# ppc_cxx is linked with -undefined dynamic_lookup, as the slice's libc++ is: the unwinder it calls (_Unwind_Resume)
# is in libunwind, which hides it from a link for Mac OS X 10.5.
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
COMMON=(-O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h")
INCLUDES=(-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include")
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
LIBGCC=$("$T-gcc" -print-libgcc-file-name)

# libc++'s headers come before the C headers, which it wraps
"$T-g++" "${COMMON[@]}" -std=gnu++17 -nostdinc++ -I"$S/src/external/libcxx/include" "${INCLUDES[@]}" \
	-c "$HERE/cxx.cpp" -o "$W/cxx.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_cxx" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/cxx.o" $HELPERS -lc++ -lSystem "$LIBGCC" -undefined dynamic_lookup

"$T-gcc" "${COMMON[@]}" -std=gnu11 "${INCLUDES[@]}" -c "$HERE/icu.c" -o "$W/icu.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_icu" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/icu.o" $HELPERS -licucore -lSystem "$LIBGCC"

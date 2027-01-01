#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc_commoncrypto (commoncrypto.c), a program for 32-bit PowerPC (Mac OS X 10.5) that checks CommonCrypto and
# corecrypto with published vectors, linked with libSystem (which re-exports libcommonCrypto) and libcorecrypto of the
# ppc slice.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# Also builds <output>_x86_64, the same program for x86_64. Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints a line for each failed check and
# "PASS, 0 failures" at the end.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-c "$HERE/commoncrypto.c" -o "$W/commoncrypto.o"
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$T-ld
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/commoncrypto.o" $HELPERS "$ROOT/usr/lib/system/libcorecrypto.dylib" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
# the same checks on x86_64, which the ppc ones are compared with (the program does not depend on the architecture)
ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-I"$S/src/external/corecrypto/include" -o "${OUT}_x86_64" "$HERE/commoncrypto.c" "$ROOT/usr/lib/system/libcorecrypto.dylib" -Wl,-syslibroot,"$ROOT"

#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc-objc, an Objective-C program for 32-bit PowerPC (Mac OS X 10.5, the fragile ABI of the NeXT runtime) that
# is linked with crt1.10.5.o, libobjc and Foundation of the ppc slice, and so runs through the ppc dyld.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# The libraries are those of the installed system root (default /usr/local/libexec/darling). The Foundation headers are
# the copy of the build directory that GCC can read (darling_ppc_mirror() in cmake/darling_ppc.cmake).
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` logs and prints "hello from ppc, 42", then
# "PASS", and exits with 0. <output>-attributedstring (attributedstring.m, which also builds for the other architectures) checks
# that the string of a mutable attributed string stays valid while it changes, and prints a line for each check and "PASS".
# <output>-cfstring-unicode (cfstring-unicode.m, which also builds for the other architectures) checks CFSTR and @"" literals
# with characters that are not ASCII (stored as UTF-16 by a toolchain with tools/ppc-toolchain's patch), and prints "PASS".
set -e
B=$(realpath "$1")
TC=$2
T="$2/bin/powerpc-apple-darwin8"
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
# build <source> <output>
build() {
	"$T-gcc" -x objective-c -fnext-runtime -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$B/src/external/foundation/ppc-mirror/foundation/include" \
		-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
		-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" \
		-c "$1" -o "$W/test.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$2" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/test.o" $HELPERS -F"$ROOT/System/Library/Frameworks" -framework Foundation -framework CoreFoundation -lobjc -lSystem \
		"$("$T-gcc" -print-libgcc-file-name)"
}
build "$HERE/hello.m" "$OUT"
build "$HERE/attributedstring.m" "$OUT-attributedstring"
build "$HERE/cfstring-unicode.m" "$OUT-cfstring-unicode"

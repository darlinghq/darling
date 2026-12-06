#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the CoreServices frameworks of the ppc slice for 32-bit PowerPC (Mac OS X 10.5):
# - ppc_carboncore (carboncore.c), linked with CarbonCore and CoreFoundation;
# - ppc_ae (ae.c), linked with AE, and its x86_64 peer ae_peer (ae_peer.c, built with the host's clang);
# - x86_64_ae, ae.c built for x86_64: the same checks between two x86_64 processes (both over XPC).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_carboncore` and
# `darling shell <output>/ppc_ae <output>/ae_peer` (and x86_64_ae in place of ppc_ae) print a line for each check and
# a PASS line at the end.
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
CS=$ROOT/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -c "$HERE/carboncore.c" -o "$W/carboncore.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carboncore" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carboncore.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -c "$HERE/ae.c" -o "$W/ae.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_ae" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/ae.o" $HELPERS "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

# The x86_64 peer
ln -sf "$LD" "$W/ld"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/ae_peer" "$HERE/ae_peer.c" "$CS/AE.framework/Versions/A/AE" "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/x86_64_ae" "$HERE/ae.c" "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"

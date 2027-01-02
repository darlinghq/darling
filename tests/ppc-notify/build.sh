#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds notify.c, the libnotify checks, for 32-bit PowerPC (Mac OS X 10.5) as ppc_notify and for x86_64 (with the
# host's clang) as x86_64_notify.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_notify <output>/x86_64_notify` and
# `darling shell <output>/x86_64_notify <output>/ppc_notify` print a line for each check and PASS at the end.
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
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$T-ld

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-c "$HERE/notify.c" -o "$W/notify.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_notify" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/notify.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"

ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/x86_64_notify" "$HERE/notify.c"

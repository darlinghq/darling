#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the ApplicationServices frameworks of the ppc slice, for 32-bit PowerPC (Mac OS X 10.5) and,
# as their counterparts, for x86_64:
# - ppc_pm and x86_64_pm (pm.c): the Process Manager of HIServices;
# - ppc_pb and x86_64_pb (pb.c): the Pasteboard Manager of HIServices between two processes;
# - ppc_qdcp (qdcp.c): QuickDraw ports in the program's own storage (OpenPort, OpenCPort, ...).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_pm`, and
# `darling shell <output>/ppc_pb <output>/x86_64_pb` (any of the two pasteboard programs with any of them as the peer).
# Each prints a line for each check and a PASS line at the end.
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
LD=$T-ld
HIS=$ROOT/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/HIServices.framework/Versions/A/HIServices
CFLIB=$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation
ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"

for t in pm pb; do
	"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -c "$HERE/$t.c" -o "$W/$t.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$t" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$t.o" $HELPERS "$HIS" "$CFLIB" \
		-lSystem "$("$T-gcc" -print-libgcc-file-name)"
	clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
		-F"$SDK/System/Library/Frameworks/CoreServices.framework/Frameworks" -F"$SDK/System/Library/Frameworks/ApplicationServices.framework/Frameworks" \
		-o "$OUT/x86_64_$t" "$HERE/$t.c" "$HIS" "$CFLIB" -Wl,-syslibroot,"$ROOT"
done

QDLIB=$ROOT/System/Library/Frameworks/ApplicationServices.framework/Versions/A/Frameworks/QD.framework/Versions/A/QD
"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -I"$S/src/frameworks/ApplicationServices/QD/include" \
	-c "$HERE/qdcp.c" -o "$W/qdcp.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_qdcp" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/qdcp.o" $HELPERS "$QDLIB" "$CFLIB" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

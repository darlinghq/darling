#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the Security and SystemConfiguration slices for 32-bit PowerPC (Mac OS X 10.5) and, as their
# counterparts, for x86_64:
# - ppc_auth and x86_64_auth (auth.c): the Authorization API;
# - ppc_proxies and x86_64_proxies (proxies.c): SCDynamicStoreCopyProxies in two processes;
# - ppc_keychain and x86_64_keychain (keychain.c): keychain items one process adds and another finds.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_auth` and
# `darling shell <output>/x86_64_proxies <output>/ppc_proxies` (and the other way round), and
# `darling shell <output>/x86_64_keychain <output>/ppc_keychain` (x86_64 adds, ppc finds) and
# `darling shell <output>/x86_64_keychain -r <output>/ppc_keychain` (ppc adds, x86_64 finds). Each prints a line
# for each check and a PASS line at the end.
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
F=$ROOT/System/Library/Frameworks
LIBS="$F/Security.framework/Versions/A/Security $F/SystemConfiguration.framework/Versions/A/SystemConfiguration $F/CoreFoundation.framework/Versions/A/CoreFoundation"
ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"

for t in auth proxies keychain; do
	"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -c "$HERE/$t.c" -o "$W/$t.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$t" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$t.o" $HELPERS $LIBS \
		-lSystem "$("$T-gcc" -print-libgcc-file-name)"
	clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
		-o "$OUT/x86_64_$t" "$HERE/$t.c" $LIBS -Wl,-syslibroot,"$ROOT"
done

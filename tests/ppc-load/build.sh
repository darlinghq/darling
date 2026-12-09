#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds, in <output directory>:
# - ppc_dlopen_all (dlopen_all.c), a program for 32-bit PowerPC (Mac OS X 10.5) that loads Foundation, ColorSync and the
#   images of the Toolbox with dlopen(RTLD_NOW), linked with crt1.10.5.o and libSystem of the ppc slice;
# - toolbox_first.pef, a PEF application that makes one classic Toolbox call (tests/ppc-cfm/fixture_first.h).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc):
# - `darling shell <output>/ppc_dlopen_all` prints a line for each image and PASS at the end, or the dlerror text of each
#   image that did not load and FAIL;
# - `darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp <output>/toolbox_first.pef`
#   prints "first Toolbox call done" and exits with 0; a launcher that cannot load its Toolbox images prints the
#   reason (a dlopen error) and exits with 1.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
mkdir -p "$OUT"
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
	-c "$HERE/dlopen_all.c" -o "$W/dlopen_all.o"
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_dlopen_all" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/dlopen_all.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
# the PEF fixture, written by a program of the build machine
cc -O1 -w -I"$S/tests/ppc-cfm" -o "$W/make_fixture" "$S/tests/ppc-cfm/make_fixture.c"
"$W/make_fixture" toolbox-first "$OUT/toolbox_first.pef"

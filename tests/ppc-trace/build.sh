#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds, in <output directory>, the programs of the tests of DARLING_PPC_TRACE (run.sh):
# - ppc_trace_spin (spin.c), a program for 32-bit PowerPC (Mac OS X 10.5) with threads that spin in guest code and wait in a
#   system call, linked with crt1.10.5.o and libSystem of the ppc slice;
# - port.pef, a PEF application that calls bridge routines of LaunchCFMApp (tests/ppc-cfm/fixture_port.h), and
#   toolbox_first.pef, one that calls a function of InterfaceLib's images and StdCLib's write (fixture_first.h).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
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
"$T-gcc" -std=gnu99 -O1 -g -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-c "$HERE/spin.c" -o "$W/spin.o"
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_trace_spin" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/spin.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
# the PEF fixtures, written by a program of the build machine
cc -O1 -w -I"$S/tests/ppc-cfm" -o "$W/make_fixture" "$S/tests/ppc-cfm/make_fixture.c"
"$W/make_fixture" toolbox-first "$OUT/toolbox_first.pef"
"$W/make_fixture" port "$OUT/port.pef"

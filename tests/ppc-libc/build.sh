#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the libc tests of the ppc slice for 32-bit PowerPC, linked with the installed libSystem: signal.c (the
# disposition of signals), long_double.c (the conversions of long double, which is a pair of doubles),
# pthread_signals.c (mutexes, condition variables and thread-specific data, with an argument under a fast interval timer),
# legacy_math.c (__inf of the math library), string.c (memmove, memcpy, memcmp, memset, bzero and memset_pattern4/8/16 at every
# alignment, length and overlap) and time.c (mach_absolute_time, its unit and the other clocks).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# The outputs are <output directory>/ppc_signal, ppc_long_double, ppc_pthread_signals, ppc_legacy_math, ppc_string and
# ppc_time. Run them in the guest
# (DARLING_EMU_GUESTS has ppc):
# each prints PASS at the end.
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
CFLAGS=(-O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -std=gnu11 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include")
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/signal.c" -o "$W/signal.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_signal" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/signal.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/long_double.c" -o "$W/long_double.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_long_double" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/long_double.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/pthread_signals.c" -o "$W/pthread_signals.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_pthread_signals" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/pthread_signals.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/legacy_math.c" -o "$W/legacy_math.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_legacy_math" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/legacy_math.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
for t in string time; do
	"$T-gcc" "${CFLAGS[@]}" -c "$HERE/$t.c" -o "$W/$t.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$t" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/$t.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"
done

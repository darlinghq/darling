#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the signal test of the ppc slice for 32-bit PowerPC: signals.c (the signal handlers of the program: asynchronous
# signals, faults, siginfo and ucontext, the masks, the alternate stack, SA_RESTART, threads), linked with the installed
# libSystem.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# The output is <output directory>/ppc_signals. Run it in the guest (DARLING_EMU_GUESTS has ppc; DARLING_PPC_CORE chooses
# the core: interpreter, cached or jit): it prints PASS at the end and exits with 0.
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
"$T-gcc" "${CFLAGS[@]}" -c "$HERE/signals.c" -o "$W/signals.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_signals" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/signals.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"

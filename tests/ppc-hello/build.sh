#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc-hello, a C program for 32-bit PowerPC (Mac OS X 10.5) that is linked with crt1.10.5.o and libSystem of
# the ppc slice, and so runs through the ppc dyld.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# The libraries are those of the installed system root (default /usr/local/libexec/darling), where libSystem finds the
# libraries it re-exports.
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints "PASS, 0 failures" and exits with 0.
# `darling shell <output> fault` makes a load from an unmapped address: the program ends with SIGSEGV.
# `darling shell <output> thread` checks threads (pthread_create and join, per-thread TSD and errno, a mutex and a
# condition variable) and prints "PASS, 0 failures" as well. `darling shell <output> process` checks fork, posix_spawn,
# execve, the exit status that waitpid reports and the bootstrap port, and prints the same.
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
	-c "$HERE/hello.c" -o "$W/hello.o"
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/hello.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"

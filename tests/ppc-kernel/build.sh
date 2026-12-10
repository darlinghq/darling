#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc-kernel, a freestanding 32-bit PowerPC program on the ppc slice of libsystem_kernel's emulation layer,
# without dyld: Darwin system calls through the BSD and Mach dispatchers, the thread's TSD base (SPR 259), darlingserver
# RPC, Mach messages with a port descriptor and MIG calls (NDR conversion both ways).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output>
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints "PASS, 0 failures" and exits with 0.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CFLAGS="-std=gnu11 -O1 -mcpu=G3 -nostdinc -isystem $2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include
	-isystem $S/cmake/ppc/include -include $S/cmake/ppc/darling-gcc-compat.h -DDARLING -I$SDK/usr/include
	-I$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include -I$S/src/external/xnu/osfmk
	-I$S/basic-headers"
"$T-as" -o "$W/start.o" "$HERE/start.s"
"$T-gcc" $CFLAGS -c "$HERE/kernel.c" -o "$W/kernel.o"
"$T-gcc" $CFLAGS -c "$HERE/libc-stubs.c" -o "$W/libc-stubs.o"
K=$B/src/external/xnu/darling/src/libsystem_kernel
"$T-ar" rcs "$W/libkernel.a" "$K"/emulation/ppc/emulation.dir/*.o "$K"/ppc/system_kernel.dir/*.o 2>/dev/null
"$T-ar" rcs "$W/libplatform.a" "$B"/src/external/libplatform/ppc/platform.dir/*.o 2>/dev/null
"$T-gcc" -nostdlib -static -e start -o "$OUT" "$W/start.o" "$W/kernel.o" "$W/libc-stubs.o" \
	"$W/libkernel.a" "$W/libplatform.a" "$W/libkernel.a" -lgcc

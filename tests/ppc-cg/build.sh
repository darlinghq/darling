#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc-cg, a Quartz 2D program for 32-bit PowerPC (Mac OS X 10.5) that is linked with the ppc slice of
# CoreGraphics. CoreGraphics draws with Onyx2D, which reaches libpng, FreeType and fontconfig of the host through the
# ppc slices of their wrappers, so the program also exercises the host-library bridge of the ppc backend. Next to it,
# <output>-windowserver asks the window server about the displays, the pointer and the windows (the X11 backend),
# <output>-coretext lays out and draws text with the ppc slice of CoreText, and <output>-imageio encodes and decodes
# images with that of ImageIO.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# The libraries are those of the installed system root (default /usr/local/libexec/darling). The headers are the copies
# of the build directory that GCC can read (darling_ppc_mirror() in cmake/darling_ppc.cmake).
#
# Run it in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>` prints a line for each check and "PASS",
# and exits with 0. The text check reads Liberation Sans through the host's fontconfig. The window-server program needs
# an X server: `darling shell env DISPLAY=<display> <output>-windowserver <screen width> <screen height> [<owner>]`
# (see windowserver.c). The others run as <output> does.
set -e
B=$(realpath "$1")
TOOLCHAIN=$2
T="$TOOLCHAIN/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CG=$B/src/external/cocotron/CoreGraphics/ppc-mirror/coregraphics
CT=$B/src/external/cocotron/CoreText/ppc-mirror/coretext
IIO=$B/src/frameworks/ImageIO/ppc-mirror/imageio
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
build() {
	local name=$1 output=$2
	shift 2
	"$T-gcc" -std=gnu99 -O1 -Wno-deprecated -Wno-multichar -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$TOOLCHAIN/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$CG/include" -I"$CT/include" -I"$IIO/include" \
		-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
		-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-idirafter "$S/framework-include" \
		-c "$HERE/$name.c" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$output" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/$name.o" $HELPERS -F"$ROOT/System/Library/Frameworks" "$@" -framework CoreGraphics -framework CoreFoundation \
		-lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
build cg "$OUT"
build windowserver "$OUT-windowserver"
build coretext "$OUT-coretext" -framework CoreText
build imageio "$OUT-imageio" -framework ImageIO
build graytext "$OUT-graytext" -framework CoreText

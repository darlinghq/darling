#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds ppc_appkit_window (window.m), an AppKit program for 32-bit PowerPC (Mac OS X 10.5), linked with the ppc slices of
# AppKit, Foundation and CoreFoundation, so that it runs through the ppc dyld and AppKit's ppc backend (X11 or Wayland).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output> [<installed Darling root>]
#
# The libraries are those of the installed system root (default /usr/local/libexec/darling). The AppKit headers are the
# copies of the build directory that GCC can read (darling_ppc_mirror() in cmake/darling_ppc.cmake). Run it in the guest
# (DARLING_EMU_GUESTS has ppc) with a display: tests/ppc-appkit/gui.sh does, on Xvfb (X11) and on headless sway (Wayland).
# <output>-close (close.m, which also builds for the other architectures) needs no input: run it with a display, it
# orders windows front, closes and frees them, and prints a line for each and PASS. <output>-ustring (ustring.m, also for
# the other architectures) shows labels with text that is not ASCII (darling-ustring.h), checks them and prints PASS.
set -e
B=$(realpath "$1")
TC=$2
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
CC=$B/src/external/cocotron
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
# build <source> <output>
build() {
	"$T-gcc" -x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc -w \
		-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-DOBJC_OLD_DISPATCH_PROTOTYPES=1 -DQD_NO_CURSOR_TYPEDEF \
		-I"$CC/AppKit/ppc-mirror/cocotron/AppKit/include" -I"$CC/AppKit/ppc-mirror/cocotron/AppKit" \
		-I"$B/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include" \
		-I"$CC/QuartzCore/ppc-mirror/quartzcore/include" -I"$CC/AppKit/ppc-mirror/coreimage-include" \
		-I"$CC/AppKit/ppc-mirror/corevideo-include" -I"$CC/CoreData/ppc-mirror/coredata/include" \
		-I"$CC/CoreText/ppc-mirror/coretext/include" -I"$CC/CoreGraphics/ppc-mirror/coregraphics/include" \
		-I"$CC/Onyx2D/ppc-mirror/onyx2d/include" \
		-I"$B/src/external/corefoundation/ppc-mirror/corefoundation" -I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
		-I"$B/src/external/foundation/ppc-mirror/foundation/include" \
		-I"$B/src/external/foundation/ppc-mirror/foundation/include/Foundation" \
		-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -I"$S/src/include" -c "$1" -o "$W/test.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$2" "$B/src/external/csu/ppc/crt1.10.5.o" \
		"$W/test.o" $HELPERS -F"$ROOT/System/Library/Frameworks" -framework AppKit -framework Foundation \
		-framework CoreFoundation -lobjc -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}
build "$HERE/window.m" "$OUT"
build "$HERE/close.m" "$OUT-close"
build "$HERE/ustring.m" "$OUT-ustring"

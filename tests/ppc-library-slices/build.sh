#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the library-slice tests for 32-bit PowerPC and x86_64. The tests cover
# the libc checked-printf long-double entry point, DiskArbitration objects,
# CoreVideo memory buffers, the four ncurses libraries, and QTKit time and
# error handling.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<Darling root>]
#
# The programs are linked to the just-built library files. Run them in the
# matching guest architecture; each prints PASS when all checks succeed.
set -e
B=$(realpath "$1")
TC=$(realpath "$2")
T="$TC/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
ROOT=$(realpath "${4:-$S/install/libexec/darling}")
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
LD=$T-ld
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"

PPC_CFLAGS=(-std=gnu11 -O1 -w -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc
	-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$B/src/external/corefoundation/ppc-mirror/corefoundation"
	-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include"
	-I"$S/framework-include" -I"$S/src/frameworks/DiskArbitration/include"
	-I"$S/src/frameworks/CoreVideo/include" -I"$S/src/external/ncurses/darling/include")

HELPERS=()
for file in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$file.S" -o "$W/$file.o"
	HELPERS+=("$W/$file.o")
done

compile_ppc_c() {
	"$T-gcc" "${PPC_CFLAGS[@]}" -c "$HERE/$1.c" -o "$W/$1.ppc.o"
}

link_ppc() {
	local name=$1
	shift
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/$name.ppc" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$name.ppc.o" "${HELPERS[@]}" "$@" \
		-F"$ROOT/System/Library/Frameworks" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
}

compile_ppc_c libc_chk
link_ppc libc_chk "$B/src/external/libc/ppc/libsystem_c.dylib"
compile_ppc_c diskarbitration
link_ppc diskarbitration "$B/src/frameworks/DiskArbitration/ppc/DiskArbitration" -framework CoreFoundation
compile_ppc_c corevideo
link_ppc corevideo "$B/src/frameworks/CoreVideo/ppc/CoreVideo" -framework CoreFoundation -framework CoreGraphics -framework OpenGL
compile_ppc_c ncurses
link_ppc ncurses "$B/src/external/ncurses/ncurses/form/ppc/libform.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/menu/ppc/libmenu.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/panel/ppc/libpanel.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/ncurses/ppc/libncurses.5.4.dylib"

"$T-gcc" -I"$B/src/frameworks/QTKit/ppc-mirror/qtkit/include" \
	-I"$B/src/external/cocotron/AppKit/ppc-mirror/cocotron/AppKit" \
	-I"$B/src/external/cocotron/AppKit/ppc-mirror/cocotron/AppKit/include" \
	-I"$B/src/external/cocotron/AppKit/ppc-mirror/cocotron" \
	-I"$B/src/external/corefoundation/ppc-mirror/corefoundation" \
	-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
	-I"$B/src/external/foundation/ppc-mirror/foundation/include" \
	-I"$B/src/external/foundation/ppc-mirror/foundation/include/Foundation" \
	-I"$B/src/external/cocotron/QuartzCore/ppc-mirror/quartzcore/include" \
	"${PPC_CFLAGS[@]}" -x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings \
	-c "$HERE/qtkit.m" -o "$W/qtkit.ppc.o"
link_ppc qtkit "$B/src/frameworks/QTKit/ppc/QTKit" -framework Foundation -framework AppKit -framework QuartzCore -lobjc

ln -s "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
INTEL_FLAGS=(-target x86_64-apple-macos10.13 -w -DTARGET_OS_WASI=0 -isysroot "$SDK" -B "$W"
	-I"$S/framework-include" -I"$S/src/frameworks/DiskArbitration/include"
	-I"$S/src/frameworks/CoreVideo/include" -I"$S/src/frameworks/QTKit/include"
	-I"$S/src/external/ncurses/darling/include"
	-F"$ROOT/System/Library/Frameworks" -Wl,-syslibroot,"$ROOT")

clang "${INTEL_FLAGS[@]}" -o "$OUT/libc_chk.x86_64" "$HERE/libc_chk.c" \
	"$B/src/external/libc/libsystem_c.dylib"
clang "${INTEL_FLAGS[@]}" -o "$OUT/diskarbitration.x86_64" "$HERE/diskarbitration.c" \
	"$B/src/frameworks/DiskArbitration/DiskArbitration" -framework CoreFoundation
clang "${INTEL_FLAGS[@]}" -o "$OUT/corevideo.x86_64" "$HERE/corevideo.c" \
	"$B/src/frameworks/CoreVideo/CoreVideo" -framework CoreFoundation -framework CoreGraphics -framework OpenGL
clang "${INTEL_FLAGS[@]}" -o "$OUT/ncurses.x86_64" "$HERE/ncurses.c" \
	"$B/src/external/ncurses/ncurses/form/libform.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/menu/libmenu.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/panel/libpanel.5.4.dylib" \
	"$B/src/external/ncurses/ncurses/ncurses/libncurses.5.4.dylib"
clang "${INTEL_FLAGS[@]}" -fobjc-exceptions -fconstant-cfstrings -o "$OUT/qtkit.x86_64" "$HERE/qtkit.m" \
	"$B/src/frameworks/QTKit/QTKit" -framework Foundation -framework AppKit -framework QuartzCore -lobjc

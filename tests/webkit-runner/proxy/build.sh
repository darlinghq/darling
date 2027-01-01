#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the guest checks of WebKit's proxy slices and the WebKit runner: proxy-legacy.m, proxy-loading.m and
# proxy-printing.m for i386 and ppc (32-bit PowerPC, Mac OS X 10.5, with the ppc slices; skipped without a ppc toolchain), and proxy-modern.m
# (WKWebView, which needs blocks) for i386. The programs are named <architecture>_<source>.
#
#   build.sh <build directory> <ppc toolchain or -> <output directory> [<installed Darling root>]
#
# Run them in the guest with a display (run.sh): each prints a line per check and "PASS, 0 failures".
set -e
B=$(realpath "$1")
TC=$2
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
ln -sf "$LD" "$W/ld"

if [ "$TC" != "-" ]; then
	T="$TC/bin/powerpc-apple-darwin8"
	CC=$B/src/external/cocotron
	HELPERS=""
	for f in saveFP restFP saveGPR restGPR; do
		"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
		HELPERS="$HELPERS $W/$f.o"
	done
	for t in proxy-legacy proxy-loading proxy-printing proxy-dom; do
		"$T-gcc" -x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings -std=gnu99 -O1 -mcpu=G3 \
			-mmacosx-version-min=10.5 -nostdinc -w \
			-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
			-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
			-DOBJC_OLD_DISPATCH_PROTOTYPES=1 -DQD_NO_CURSOR_TYPEDEF \
			-I"$B/src/frameworks/WebKit/ppc-mirror/webkit/include" \
			-I"$CC/AppKit/ppc-mirror/cocotron/AppKit/include" -I"$CC/AppKit/ppc-mirror/cocotron/AppKit" \
			-I"$B/src/private-frameworks/UIFoundation/ppc-mirror/uifoundation/include" \
			-I"$CC/QuartzCore/ppc-mirror/quartzcore/include" -I"$CC/AppKit/ppc-mirror/coreimage-include" \
			-I"$CC/AppKit/ppc-mirror/corevideo-include" -I"$CC/CoreData/ppc-mirror/coredata/include" \
			-I"$CC/CoreText/ppc-mirror/coretext/include" -I"$CC/CoreGraphics/ppc-mirror/coregraphics/include" \
			-I"$CC/Onyx2D/ppc-mirror/onyx2d/include" \
			-I"$B/src/external/corefoundation/ppc-mirror/corefoundation" \
			-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
			-I"$B/src/external/foundation/ppc-mirror/foundation/include" \
			-I"$B/src/external/foundation/ppc-mirror/foundation/include/Foundation" \
			-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
			-I"$S/framework-include" -c "$HERE/$t.m" -o "$W/$t.o"
		"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$t" \
			"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$t.o" $HELPERS -F"$ROOT/System/Library/Frameworks" \
			-framework WebKit -framework Carbon -framework AppKit -framework Foundation -framework CoreFoundation \
			-framework ApplicationServices -lobjc -lSystem "$("$T-gcc" -print-libgcc-file-name)"
	done
fi

for t in proxy-legacy proxy-loading proxy-printing proxy-dom proxy-modern; do
	clang -target i386-apple-macos10.13 -isysroot "$SDK" -B "$W" -w -Wl,-syslibroot,"$ROOT" \
		-I"$S/src/frameworks/WebKit/include" -idirafter "$S/framework-include" -o "$OUT/i386_$t" "$HERE/$t.m" \
		-framework WebKit -framework Carbon -framework AppKit -framework Foundation -framework ApplicationServices
done

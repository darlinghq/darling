#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the files of the ppc-fat-slice test: fatprobe (fatprobe.c) for ppc, i386 and x86_64, joined into universal
# files, and the thin files. The guest runs them with run.sh.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Output files:
#   fat          ppc, i386 and x86_64 slices
#   fat-nonppc   i386 and x86_64 slices (a universal file without the PowerPC half)
#   fat-ppc      ppc and i386 slices
#   thin.ppc, thin.i386, thin.x86_64   the slices alone
# The i386 and x86_64 slices are built by the host's clang against the SDK of the source tree and linked with the
# ld64 of the build, as the other guest tests are; the ppc slice by the toolchain's GCC and ld, as tests/ppc-hello.
set -e
B=$(realpath "$1")
T="$2/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
LD=$T-ld
LIPO=$B/src/external/cctools-port/cctools/misc/lipo
SIGN=$B/src/buildtools/adhoc-sign
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"

# the Intel slices
ln -s "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
for arch in i386 x86_64; do
	flags=()
	for u in "$SDK"/System/Library/Frameworks/*.framework/Frameworks; do flags+=(-iframework "$u"); done
	# the define only for x86_64: libsystem_c of the i386 slice has the $UNIX2003 variants (see guest-cc.sh)
	[ $arch = x86_64 ] && flags+=(-D__DARWIN_ONLY_UNIX_CONFORMANCE=1)
	clang -target "$arch-apple-macos10.13" -isysroot "$SDK" -B "$W" "${flags[@]}" -Wl,-syslibroot,"$ROOT" \
		-o "$OUT/thin.$arch" "$HERE/fatprobe.c"
	"$SIGN" "$OUT/thin.$arch" >/dev/null
done

# the ppc slice
"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-c "$HERE/fatprobe.c" -o "$W/fatprobe.o"
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/thin.ppc" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/fatprobe.o" $HELPERS -lSystem "$("$T-gcc" -print-libgcc-file-name)"

"$LIPO" -create -arch ppc "$OUT/thin.ppc" -arch i386 "$OUT/thin.i386" -arch x86_64 "$OUT/thin.x86_64" -output "$OUT/fat"
"$LIPO" -create -arch i386 "$OUT/thin.i386" -arch x86_64 "$OUT/thin.x86_64" -output "$OUT/fat-nonppc"
"$LIPO" -create -arch ppc "$OUT/thin.ppc" -arch i386 "$OUT/thin.i386" -output "$OUT/fat-ppc"
chmod +x "$OUT"/fat "$OUT"/fat-nonppc "$OUT"/fat-ppc

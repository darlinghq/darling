#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the AltiVec tests of the ppc slice for 32-bit PowerPC, linked with the installed libSystem and CarbonCore.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# The output is <output directory>/ppc_altivec (altivec.c) and <output directory>/slices/<name>/{program,library.dylib},
# universal files whose PowerPC slices are for the processors in <name>. Run them in the guest with run.sh.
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
CFLAGS=(-O1 -w -mcpu=G3 -mno-altivec -mmacosx-version-min=10.5 -std=gnu11 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h"
	-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include"
	-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include"
	-I"$S/framework-include")
HELPERS=()
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS+=("$W/$f.o")
done
LIBGCC=$("$T-gcc" -print-libgcc-file-name)
CRT=$B/src/external/csu/ppc/crt1.10.5.o
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
LIPO=$B/src/external/cctools-port/cctools/misc/lipo
link() {
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" "$@" "${HELPERS[@]}" -lSystem "$LIBGCC"
}

"$T-gcc" "${CFLAGS[@]}" -c "$HERE/altivec.c" -o "$W/altivec.o"
"$T-as" -force_cpusubtype_ALL "$HERE/vectors.s" -o "$W/vectors.o"
link -o "$OUT/ppc_altivec" "$CRT" "$W/altivec.o" "$W/vectors.o" \
	"$ROOT/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"

# A thin program and library per processor. The code is the same but for the name; the CPU subtype of the header is set
# to the processor's.
subtype() {
	case $1 in ppc) echo 0;; ppc750) echo 9;; ppc7400) echo 10;; ppc7450) echo 11;; ppc970) echo 100;; esac
}
for slice in ppc ppc750 ppc7400 ppc7450 ppc970; do
	"$T-gcc" "${CFLAGS[@]}" -DLIBRARY -DSLICE="\"$slice\"" -c "$HERE/slice.c" -o "$W/library.o"
	"$T-gcc" "${CFLAGS[@]}" -DSLICE="\"$slice\"" -c "$HERE/slice.c" -o "$W/program.o"
	link -dylib -install_name @executable_path/library.dylib -o "$W/$slice.dylib" "$W/library.o"
	link -o "$W/$slice" "$CRT" "$W/program.o" "$W/$slice.dylib"
	python3 -I - "$(subtype $slice)" "$W/$slice" "$W/$slice.dylib" <<'EOF'
import struct, sys
for name in sys.argv[2:]:
    with open(name, "r+b") as f:
        f.seek(8)
        f.write(struct.pack(">I", int(sys.argv[1])))
EOF
done
# universal <name> <slices>: the slices in the order they are given
universal() {
	local name=$1 suffix target args
	shift
	mkdir -p "$OUT/slices/$name"
	for suffix in "" .dylib; do
		target=program
		[ -n "$suffix" ] && target=library.dylib
		args=()
		for slice in "$@"; do args+=("$W/$slice$suffix"); done
		"$LIPO" -create "${args[@]}" -output "$OUT/slices/$name/$target"
		chmod +x "$OUT/slices/$name/$target"
	done
}
universal all ppc970 ppc ppc7450 ppc750 ppc7400
universal g3-g5 ppc970 ppc750
universal all-g4 ppc ppc7400
universal all-g5 ppc970 ppc
universal g4 ppc7400 ppc970

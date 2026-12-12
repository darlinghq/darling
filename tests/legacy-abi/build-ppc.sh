#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of tests/src that are about the legacy ABI and the frameworks of Mac OS X 10.5 and earlier (the
# programs listed below) for 32-bit PowerPC (Mac OS X 10.5), as ppc_<name> in the output directory, and
# ppc_prebound_libsystem_kernel_legacy_select, the select program made a prebound program (make_prebound.py).
# Each program includes the Foundation headers (the copies of the build directory that GCC can read, see
# darling_ppc_mirror() in cmake/darling_ppc.cmake) and links the Cocoa umbrella only, as a program built for
# Mac OS X does: the symbols of Foundation are bound through Cocoa's re-exports.
#
#   build-ppc.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_<name>` exits with 0 and prints
# "PASS, 0 failures".
set -e
B=$(realpath "$1")
TC=$(realpath "$2")
T="$TC/bin/powerpc-apple-darwin8"
OUT=$(realpath -m "$3")
ROOT=$(realpath "${4:-/usr/local/libexec/darling}")
HERE=$(dirname "$(realpath "$0")")
S=$(realpath "$HERE/../..")
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir -p "$OUT"
SDK=$S/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk
# the register save and restore routines GCC calls, private to every image (as in the libraries of the slice)
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
F=$ROOT/System/Library/Frameworks

for name in foundation_constant_string_fragile foundation_handler2_fragile foundation_legacy_locale_keys libsystem_kernel_legacy_select foundation_enumerator_mutation quicktime_enter_movies preferencepanes_legacy_abi imageio_source_nil_data imageio_tiff_premultiplied_rgba; do
	src=$S/tests/src/$name.m
	[ -f "$src" ] || src=$S/tests/src/$name.c
	# the framework a test is about, besides Cocoa
	case $name in
	quicktime_*) framework="-framework QuickTime" ;;
	preferencepanes_*) framework="-framework PreferencePanes" ;;
	imageio_*) framework="-framework ImageIO" ;;
	*) framework="" ;;
	esac
	"$T-gcc" -x objective-c -fnext-runtime -fobjc-exceptions -fconstant-cfstrings -std=gnu99 -O1 -mcpu=G3 \
		-mmacosx-version-min=10.5 -nostdinc -w \
		-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-DOBJC_OLD_DISPATCH_PROTOTYPES=1 \
		-I"$B/src/external/corefoundation/ppc-mirror/corefoundation" \
		-I"$B/src/external/corefoundation/ppc-mirror/corefoundation/include" \
		-I"$B/src/external/foundation/ppc-mirror/foundation/include" \
		-I"$B/src/external/foundation/ppc-mirror/foundation/include/Foundation" \
		-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -c "$src" -o "$W/$name.o"
	"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$name" \
		"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$name.o" $HELPERS -F"$F" -framework Cocoa $framework -lobjc -lSystem \
		"$("$T-gcc" -print-libgcc-file-name)"
done

# the same select program as a program that was prebound (Mac OS X 10.2 to 10.4): its lazy pointers hold the addresses of
# libraries that are not where they were, and dyld must put them right
python3 "$HERE/make_prebound.py" "$OUT/ppc_libsystem_kernel_legacy_select" "$OUT/ppc_prebound_libsystem_kernel_legacy_select"
chmod +x "$OUT/ppc_prebound_libsystem_kernel_legacy_select"

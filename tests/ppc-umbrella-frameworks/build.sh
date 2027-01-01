#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of tests/src for the frameworks under the CoreServices and ApplicationServices umbrellas (Open
# Transport, SearchKit, DictionaryServices, ATSUI, ColorSync) for 32-bit PowerPC (Mac OS X 10.5), as ppc_<name> in the
# output directory. Each program links its umbrella framework only, as -framework CoreServices or -framework
# ApplicationServices does for a program built against the 10.5 SDK, and reaches the framework under it through the
# umbrella's re-exports.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc), as the x86 builds of the same programs: `darling shell
# <output>/ppc_<name>` exits with 0, or prints the failed checks.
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
CF=$B/src/external/corefoundation/ppc-mirror/corefoundation
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
F=$ROOT/System/Library/Frameworks

build() {
	local umbrella=$1
	shift
	for name in "$@"; do
		"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
			-isystem "$TC/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
			-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" -I"$CF/include" \
			-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
			-I"$S/framework-include" -c "$S/tests/src/$name.c" -o "$W/$name.o"
		"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_$name" \
			"$B/src/external/csu/ppc/crt1.10.5.o" "$W/$name.o" $HELPERS \
			"$F/$umbrella.framework/Versions/A/$umbrella" -lSystem "$("$T-gcc" -print-libgcc-file-name)"
	done
}

build CoreServices open_transport_endpoints open_transport_transfer ot_option_management_null_result \
	searchkit_summary_basic searchkit_summary_boundaries dictionaryservices_dictionaries
build ApplicationServices atsui_draw atsui_fonts atsui_highlight atsui_layout atsui_style colorsync_legacy_profiles

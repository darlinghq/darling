#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the CoreServices frameworks of the ppc slice for 32-bit PowerPC (Mac OS X 10.5):
# - ppc_carboncore (carboncore.c), linked with CarbonCore and CoreFoundation;
# - ppc_mp_contention (../src/mp_contention.c, the Multiprocessing Services objects used by several tasks), linked with
#   CarbonCore and CoreFoundation; the arguments "300 300" make it run a shorter round on the emulated processor;
# - ppc_blockmove_linkage (blockmove_linkage.c), linked with CarbonCore: the block-move routines over the caller's linkage area;
# - ppc_carboncore_fp (../src/carboncore_fp.c) and ppc_carbon_numerics_link (../src/carbon_numerics_link.c, linked with Carbon alone): the
#   numerics of fp.h;
# - ppc_carboncore_string_compare (../src/carboncore_string_compare.c) and ppc_carbon_string_link (../src/carbon_string_link.c, linked with Carbon alone):
#   numtostring, relstring, RelString and lowMem;
# - ppc_time_manager (time_manager.c), linked with CarbonCore and CoreFoundation: the Time Manager at 60 Hz with negative counts;
# - ppc_ae (ae.c), linked with AE, and its x86_64 peer ae_peer (ae_peer.c, built with the host's clang);
# - x86_64_ae, ae.c built for x86_64: the same checks between two x86_64 processes (both over XPC);
# - ppc_code_fragments (code_fragments.c), linked with CarbonCore: GetSharedLibrary and FindSymbol through the loader hook,
#   and a compile check of ../ppc-cfm/check_constants.c (LaunchCFMApp's constants against Darling's headers);
# - ppc_ls (ls.c), linked with LaunchServices, and the application it opens documents with, ls_app (ls_app.c), built
#   for x86_64 as ls_app_x86_64 and for ppc as ls_app_ppc; x86_64_ls, ls.c built for x86_64.
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_carboncore` and
# `darling shell <output>/ppc_ae <output>/ae_peer` (and x86_64_ae in place of ppc_ae) print a line for each check and
# a PASS line at the end, as does `darling shell <output>/ppc_ls <output>/ls_app_x86_64 <output>/ls_app_ppc`.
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
CF=$B/src/external/corefoundation/ppc-mirror/corefoundation
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$T-ld
ppc_cc() {
	"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
		-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
		-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
		-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
		-I"$S/framework-include" -I"$S/src/frameworks/CoreServices/src/CarbonCore" -I"$S/src/libpef/include" \
		-I"$S/src/frameworks/Carbon/LaunchCFMApp" -c "$1" -o "$3"
}
CS=$ROOT/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -c "$HERE/carboncore.c" -o "$W/carboncore.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carboncore" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carboncore.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -c "$S/tests/src/mp_contention.c" -o "$W/mp_contention.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_mp_contention" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/mp_contention.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

"$T-gcc" -std=gnu99 -O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc \
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include" \
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h" \
	-I"$CF/include" -I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include" \
	-I"$S/framework-include" -c "$HERE/ae.c" -o "$W/ae.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_ae" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/ae.o" $HELPERS "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

# The x86_64 peer
ln -sf "$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld" "$W/ld"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/ae_peer" "$HERE/ae_peer.c" "$CS/AE.framework/Versions/A/AE" "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/x86_64_ae" "$HERE/ae.c" "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"

# the block-move routines over the caller's own linkage area (blockmove_linkage.c)
ppc_cc "$HERE/blockmove_linkage.c" "$2" "$W/blockmove_linkage.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_blockmove_linkage" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/blockmove_linkage.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

# the numerics of fp.h (tests/src/carboncore_fp.c) linked with CarbonCore, and the same symbols reached through Carbon alone
# (tests/src/carbon_numerics_link.c: a program that references pi loads only if Carbon re-exports it from CarbonCore)
ppc_cc "$S/tests/src/carboncore_fp.c" "$2" "$W/carboncore_fp.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carboncore_fp" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carboncore_fp.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"
ppc_cc "$S/tests/src/carbon_numerics_link.c" "$2" "$W/carbon_numerics_link.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carbon_numerics_link" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carbon_numerics_link.o" $HELPERS \
	"$ROOT/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

# numtostring, relstring, RelString and lowMem (tests/src/carboncore_string_compare.c) linked with CarbonCore, and the same symbols reached
# through Carbon alone (tests/src/carbon_string_link.c)
ppc_cc "$S/tests/src/carboncore_string_compare.c" "$2" "$W/carboncore_string_compare.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carboncore_string_compare" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carboncore_string_compare.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"
ppc_cc "$S/tests/src/carbon_string_link.c" "$2" "$W/carbon_string_link.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_carbon_string_link" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/carbon_string_link.o" $HELPERS \
	"$ROOT/System/Library/Frameworks/Carbon.framework/Versions/A/Carbon" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

# the numbers of LaunchCFMApp's connection table against MacErrors.h and CodeFragments.h: compiles or does not
ppc_cc "$S/tests/ppc-cfm/check_constants.c" "$2" "$W/check_constants.o"
ppc_cc "$HERE/code_fragments.c" "$2" "$W/code_fragments.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_code_fragments" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/code_fragments.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

ppc_cc "$HERE/ls.c" "$2" "$W/ls.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_ls" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/ls.o" $HELPERS "$CS/LaunchServices.framework/Versions/A/LaunchServices" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"
ppc_cc "$HERE/ls_app.c" "$2" "$W/ls_app.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ls_app_ppc" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/ls_app.o" $HELPERS "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/ls_app_x86_64" "$HERE/ls_app.c" "$CS/AE.framework/Versions/A/AE" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"
clang -target x86_64-apple-macos11 -isysroot "$SDK" -B "$W" -Wl,-dylib_file,"/usr/lib/system/libsystem_containermanager.dylib:$ROOT/usr/lib/system/libsystem_containermanager.dylib" -D__DARWIN_ONLY_UNIX_CONFORMANCE=1 -w \
	-o "$OUT/x86_64_ls" "$HERE/ls.c" "$CS/LaunchServices.framework/Versions/A/LaunchServices" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation"
ppc_cc "$HERE/time_manager.c" "$2" "$W/time_manager.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_time_manager" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/time_manager.o" $HELPERS "$CS/CarbonCore.framework/Versions/A/CarbonCore" \
	"$ROOT/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation" \
	-lSystem "$("$T-gcc" -print-libgcc-file-name)"

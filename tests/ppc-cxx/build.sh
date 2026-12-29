#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Builds the tests of the C++ runtime of the ppc slice for 32-bit PowerPC (Mac OS X 10.5): ppc_cxx (cxx.cpp) is C++
# code linked with the slice's libc++ (/usr/lib/libc++.1.dylib, which re-exports libc++abi), compiled with the GCC
# cross toolchain against the tree's libc++ headers as the ppc C++ code of the tree is; ppc_icu (icu.c) calls ICU,
# C++ code that runs on that libc++, through its C interface; ppc_cxx_105 (cxx105.cpp) is a C++ program built the
# way of Mac OS X 10.4 and 10.5, against libstdc++ 4.2.1's headers, linked with /usr/lib/libstdc++.6.dylib and binding
# the unwinder to /usr/lib/libgcc_s.1.dylib (checked here). ppc_eh and ppc_eh_105 (eh.cpp, with a library of their own,
# libeh.dylib and libeh_105.dylib from ehlib.cpp) check exceptions and run-time type information against libc++ and
# the way of Mac OS X 10.5; ppc_eh also has a library built against libstdc++ in the process (libehstd.dylib, ehstd.cpp).
#
#   build.sh <build directory configured with DARLING_PPC> <ppc toolchain> <output directory> [<installed Darling root>]
#
# Run them in the guest (DARLING_EMU_GUESTS has ppc): `darling shell <output>/ppc_cxx` (and ppc_icu, ppc_cxx_105, ppc_eh,
# ppc_eh_105)
# prints a line for each check and a PASS line at the end.
#
# ppc_cxx is linked with -undefined dynamic_lookup, as the slice's libc++ is: the unwinder it calls (_Unwind_Resume)
# is in libunwind, which hides it from a link for Mac OS X 10.5.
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
COMMON=(-O1 -mcpu=G3 -mmacosx-version-min=10.5 -nostdinc
	-isystem "$2/lib/gcc/powerpc-apple-darwin8/$("$T-gcc" -dumpversion)/include"
	-isystem "$S/cmake/ppc/include" -include "$S/cmake/ppc/darling-gcc-compat.h")
INCLUDES=(-I"$SDK/usr/include" -I"$B/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk/usr/include")
HELPERS=""
for f in saveFP restFP saveGPR restGPR; do
	"$T-gcc" -c -x assembler-with-cpp "$S/src/external/compiler-rt/lib/builtins/ppc/$f.S" -o "$W/$f.o"
	HELPERS="$HELPERS $W/$f.o"
done
LD=$B/src/external/cctools-port/cctools/ld64/src/x86_64-apple-darwin20-ld
LIBGCC=$("$T-gcc" -print-libgcc-file-name)

# libc++'s headers come before the C headers, which it wraps
"$T-g++" "${COMMON[@]}" -std=gnu++17 -nostdinc++ -I"$S/src/external/libcxx/include" "${INCLUDES[@]}" \
	-c "$HERE/cxx.cpp" -o "$W/cxx.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_cxx" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/cxx.o" $HELPERS -lc++ -lSystem "$LIBGCC" -undefined dynamic_lookup

"$T-gcc" "${COMMON[@]}" -std=gnu11 "${INCLUDES[@]}" -c "$HERE/icu.c" -o "$W/icu.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_icu" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/icu.o" $HELPERS -licucore -lSystem "$LIBGCC"

# Mac OS X 10.5's way: no dynamic lookup, the unwinder comes from libgcc_s.1
"$T-g++" "${COMMON[@]}" -std=gnu++14 -nostdinc++ -I"$S/src/external/libstdcxx/include/c++/4.2.1" "${INCLUDES[@]}" \
	-c "$HERE/cxx105.cpp" -o "$W/cxx105.o"
"$T-g++" "${COMMON[@]}" -mmacosx-version-min=10.4 -mlong-double-64 -std=gnu++14 -nostdinc++ -I"$S/src/external/libstdcxx/include/c++/4.2.1" \
	"${INCLUDES[@]}" -c "$HERE/cxx105_ldbl64.cpp" -o "$W/cxx105_ldbl64.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_cxx_105" \
	"$B/src/external/csu/ppc/crt1.10.5.o" "$W/cxx105.o" "$W/cxx105_ldbl64.o" $HELPERS -lstdc++.6 -lgcc_s.1 -lSystem "$LIBGCC"
if ! "$T-nm" -m "$OUT/ppc_cxx_105" | grep -q "_Unwind_Resume (from libgcc_s)"; then
	echo "ppc_cxx_105 does not bind _Unwind_Resume to libgcc_s.1" >&2
	exit 1
fi

# Exceptions and run-time type information across images. A library links as its program does; it finds its
# libraries next to the program.
DYLIB=(-arch ppc -dylib -macosx_version_min 10.5 -syslibroot "$ROOT" "$B/src/external/csu/ppc/dylib1.10.5.o")
CXX_LIBCXX=("${COMMON[@]}" -std=gnu++17 -nostdinc++ -I"$S/src/external/libcxx/include" "${INCLUDES[@]}")
CXX_105=("${COMMON[@]}" -std=gnu++14 -nostdinc++ -I"$S/src/external/libstdcxx/include/c++/4.2.1" "${INCLUDES[@]}")
"$T-g++" "${CXX_LIBCXX[@]}" -c "$HERE/ehlib.cpp" -o "$W/ehlib.o"
"$LD" "${DYLIB[@]}" -install_name @executable_path/libeh.dylib -o "$OUT/libeh.dylib" "$W/ehlib.o" $HELPERS \
	-lc++ -lSystem "$LIBGCC" -undefined dynamic_lookup
"$T-g++" "${CXX_105[@]}" -c "$HERE/ehstd.cpp" -o "$W/ehstd.o"
"$LD" "${DYLIB[@]}" -install_name @executable_path/libehstd.dylib -o "$OUT/libehstd.dylib" "$W/ehstd.o" $HELPERS \
	-lstdc++.6 -lgcc_s.1 -lSystem "$LIBGCC"
"$T-g++" "${CXX_LIBCXX[@]}" -DEH_WITH_STDCXX_IMAGE -c "$HERE/eh.cpp" -o "$W/eh.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_eh" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/eh.o" $HELPERS "$OUT/libeh.dylib" "$OUT/libehstd.dylib" -lc++ -lSystem "$LIBGCC" -undefined dynamic_lookup

"$T-g++" "${CXX_105[@]}" -c "$HERE/ehlib.cpp" -o "$W/ehlib_105.o"
"$LD" "${DYLIB[@]}" -install_name @executable_path/libeh_105.dylib -o "$OUT/libeh_105.dylib" "$W/ehlib_105.o" $HELPERS \
	-lstdc++.6 -lgcc_s.1 -lSystem "$LIBGCC"
"$T-g++" "${CXX_105[@]}" -c "$HERE/eh.cpp" -o "$W/eh_105.o"
"$LD" -arch ppc -macosx_version_min 10.5 -syslibroot "$ROOT" -o "$OUT/ppc_eh_105" "$B/src/external/csu/ppc/crt1.10.5.o" \
	"$W/eh_105.o" $HELPERS "$OUT/libeh_105.dylib" -lstdc++.6 -lgcc_s.1 -lSystem "$LIBGCC"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the private arm64 libc++abi.dylib (libc++abi + libunwind + __cxa_demangle stub) with threads enabled against our private libSystem.
# Env: EXT (build-macos/dyld/ext), OUT (build-macos/cxx/out), SKIP_FETCH=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
OUT="${OUT:-$REPO/build-macos/cxx/out}"
LS="$REPO/src/startup/mldr/macos/libsystem"
DYLD_PORT="$REPO/src/startup/mldr/macos/dyld-port"
RES="$(clang -print-resource-dir)/include"
[ "$(uname -m)" = arm64 ] || { echo "FAIL: arm64 host expected" >&2; exit 2; }
mkdir -p "$OUT"
W="$OUT/cxx-build"
if [ ! -e "$W/.cxx-build" ]; then
	[ ! -e "$W" ] || [ -z "$(ls -A "$W")" ] || { echo "FAIL: $W exists without its marker; move it away"; exit 1; }
	mkdir -p "$W"
	: > "$W/.cxx-build"
fi
[ "$(basename "$W")" = cxx-build ] || exit 1
if [ "${SKIP_FETCH:-0}" != 1 ]; then
	"$DYLD_PORT/fetch.sh" "$EXT" > "$W/fetch.log" 2>&1 || { cat "$W/fetch.log"; exit 1; }
fi

ABI="$EXT/libcxxabi"
UNW="$EXT/libunwind"
[ -d "$ABI/src" ] && [ -d "$UNW/libunwind/src" ] && [ -d "$EXT/libcxx/include" ] || { echo "FAIL: missing fetched sources in $EXT" >&2; exit 2; }
# shellcheck source=../dyld-port/cxxrt-sources.sh
. "$DYLD_PORT/cxxrt-sources.sh"

OBJ="$W/obj"
mkdir -p "$OBJ"
rm -f "$OBJ"/*.o "$OBJ"/*.err "$OBJ"/*.d
SYSINC=(-nostdinc -isystem "$LS/libc/include" -isystem "$RES")
CXXI=(-nostdinc++ -isystem "$EXT/libcxx/include")
CF=(-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -w "-D__OSX_AVAILABLE_STARTING(a,b)=")
OBJS=()

for f in "${CXXRT_ABI_SRCS[@]}"; do
	clang "${CF[@]}" -x c++ -std=c++23 "${CXXI[@]}" "${CXXRT_ABI_FLAGS[@]}" "${SYSINC[@]}" \
		-MD -MF "$OBJ/abi_$f.d" -c "$ABI/src/$f.cpp" -o "$OBJ/abi_$f.o" 2> "$OBJ/abi_$f.err" || { cat "$OBJ/abi_$f.err"; echo "FAIL abi/$f"; exit 1; }
	OBJS+=("$OBJ/abi_$f.o")
done
for f in "${CXXRT_UNW_SRCS[@]}"; do
	case "$f" in
	*.c) std=(-x c -std=gnu11) ;;
	*.S) std=(-x assembler-with-cpp) ;;
	*) std=(-x c++ -std=c++23 "${CXXI[@]}") ;;
	esac
	clang "${CF[@]}" "${std[@]}" "${CXXRT_UNW_FLAGS[@]}" "${SYSINC[@]}" \
		-MD -MF "$OBJ/unw_$f.d" -c "$UNW/libunwind/src/$f" -o "$OBJ/unw_$f.o" 2> "$OBJ/unw_$f.err" || { cat "$OBJ/unw_$f.err"; echo "FAIL unw/$f"; exit 1; }
	OBJS+=("$OBJ/unw_$f.o")
done
clang "${CF[@]}" -x c -std=gnu11 "${SYSINC[@]}" \
	-MD -MF "$OBJ/demangle.d" -c "$HERE/cxa_demangle_stub.c" -o "$OBJ/demangle.o" 2> "$OBJ/demangle.err" || { cat "$OBJ/demangle.err"; echo "FAIL demangle"; exit 1; }
OBJS+=("$OBJ/demangle.o")

# Link against our private libSystem.tbd only; -no_fixup_chains matches the in-launcher/private-root dylib format.
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libc++abi.dylib \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-L"$LS" -lSystem "${OBJS[@]}" -o "$OUT/libc++abi.dylib" 2> "$W/link.err" || { cat "$W/link.err"; echo "FAIL link libc++abi.dylib"; exit 1; }
codesign -s - -f "$OUT/libc++abi.dylib" 2> "$W/codesign.err" || { cat "$W/codesign.err" >&2; echo "FAIL codesign libc++abi.dylib" >&2; exit 1; }
echo "built $OUT/libc++abi.dylib (${#OBJS[@]} objects)"

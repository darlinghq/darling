#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the private arm64 libc++.1.dylib (non-localization/non-filesystem LLVM libcxx + re-exported libc++abi.dylib)
# against our private libSystem at -O2 with zero Apple SDK headers.
# Env: EXT (build-macos/dyld/ext), OUT (build-macos/cxx/out), CXXABI_OUT ($OUT), SKIP_FETCH=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"; EXT="${EXT%/}"
OUT="${OUT:-$REPO/build-macos/cxx/out}"; OUT="${OUT%/}"
CXXABI_OUT="${CXXABI_OUT:-$OUT}"; CXXABI_OUT="${CXXABI_OUT%/}"
LS="$REPO/src/startup/mldr/macos/libsystem"
DYLD_PORT="$REPO/src/startup/mldr/macos/dyld-port"
LIBCXXABI_DIR="$REPO/src/startup/mldr/macos/libcxxabi"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"
RES="$(clang -print-resource-dir)/include"
. "$HERE/../host/host_arch.sh"
require_host_arch arm64 "the guest libc++ is built and run by the arm64-native path"
. "$HERE/../libsystem/libc/shared_cache.sh"
refuse_shared "$OUT"
mkdir -p "$OUT"
W="$OUT/libcxx-build"
if [ ! -e "$W/.libcxx-build" ]; then
	[ ! -e "$W" ] || [ -z "$(ls -A "$W")" ] || { echo "FAIL: $W exists without its marker; move it away" >&2; exit 1; }
	mkdir -p "$W"
	: > "$W/.libcxx-build"
fi
[ "$(basename "$W")" = libcxx-build ] || exit 1
if [ "${SKIP_FETCH:-0}" != 1 ]; then
	"$DYLD_PORT/fetch.sh" "$EXT" > "$W/fetch.log" 2>&1 || { cat "$W/fetch.log" >&2; exit 1; }
fi
if [ "$CXXABI_OUT" = "$OUT" ] || [ ! -f "$CXXABI_OUT/libc++abi.dylib" ]; then
	EXT="$EXT" OUT="$CXXABI_OUT" SKIP_FETCH=1 "$LIBCXXABI_DIR/build.sh"
fi

LIBCXX="$EXT/libcxx"
LIBCXXABI="$EXT/libcxxabi"
[ -d "$LIBCXX/src" ] && [ -d "$LIBCXX/include" ] && [ -d "$LIBCXXABI/include" ] || { echo "FAIL: missing fetched sources in $EXT" >&2; exit 2; }

SRCS=(
	algorithm.cpp any.cpp bind.cpp call_once.cpp charconv.cpp chrono.cpp
	error_category.cpp exception.cpp expected.cpp functional.cpp hash.cpp
	legacy_pointer_safety.cpp memory.cpp memory_resource.cpp new_handler.cpp
	new_helpers.cpp optional.cpp print.cpp random_shuffle.cpp
	ryu/d2fixed.cpp ryu/d2s.cpp ryu/f2s.cpp
	stdexcept.cpp string.cpp system_error.cpp typeinfo.cpp valarray.cpp
	variant.cpp vector.cpp verbose_abort.cpp
	atomic.cpp barrier.cpp condition_variable_destructor.cpp condition_variable.cpp
	future.cpp mutex_destructor.cpp mutex.cpp shared_mutex.cpp thread.cpp
	random.cpp
)

OBJ="$W/obj"
mkdir -p "$OBJ"
rm -f "$OBJ"/*.o "$OBJ"/*.err "$OBJ"/*.d
CF=(-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -w -std=c++23 -fno-aligned-allocation
	-D_LIBCPP_BUILDING_LIBRARY -DLIBCXX_BUILDING_LIBCXXABI -D_LIBCPP_SRC_INCLUDE_APPLE_AVAILABILITY_H \
	-D_LIBCPP_DARLING_NO_GCC_EMPTY_STRING_CHECK=1 \
	-nostdinc -nostdinc++ -isystem "$HERE" -isystem "$LIBCXX/include" -I"$LIBCXX/src" -I"$LIBCXXABI/include"
	-isystem "$LS/libc/include" -isystem "$RES")
OBJS=()

for f in "${SRCS[@]}"; do
	base="${f//\//_}"
	clang "${CF[@]}" -MD -MF "$OBJ/$base.d" -c "$LIBCXX/src/$f" -o "$OBJ/$base.o" 2> "$OBJ/$base.err" || { cat "$OBJ/$base.err" >&2; echo "FAIL libcxx/$f" >&2; exit 1; }
	OBJS+=("$OBJ/$base.o")
done

# Re-export libc++abi.dylib so callers link -lc++.1 alone, matching Apple's libc++.1.dylib layout.
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libc++.1.dylib \
	-Wl,-reexport_library,"$CXXABI_OUT/libc++abi.dylib" \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-L"$LS" -lSystem "${OBJS[@]}" -o "$OUT/libc++.1.dylib" 2> "$W/link.err" || { cat "$W/link.err" >&2; echo "FAIL link libc++.1.dylib" >&2; exit 1; }
codesign -s - -f "$OUT/libc++.1.dylib" 2> "$W/codesign.err" || { cat "$W/codesign.err" >&2; echo "FAIL codesign libc++.1.dylib" >&2; exit 1; }

# Verify clean-room headers (-MD), linkage (otool -L / LC_REEXPORT_DYLIB), imports (nm -u), and core exports.
rc=0
grep -l -F -e '.sdk/' ${SDK:+-e "$SDK/"} "$OBJ"/*.d > "$W/sdk-leak.txt" || rc=$?
if [ "$rc" = 0 ]; then
	echo "FAIL: Xcode SDK header leaked into -MD:" >&2; cat "$W/sdk-leak.txt" >&2; exit 1
elif [ "$rc" -ge 2 ]; then
	echo "FAIL: grep error scanning -MD files (rc=$rc)" >&2; exit 1
fi
cat "$OBJ"/*.d | tr ' \\' '\n\n' | grep '^/' | LC_ALL=C sort -u > "$W/deps-abs.txt"
others="$(awk -v p1="$LS/libc/include/" -v p2="$RES/" -v p3="$LIBCXX/" -v p4="$LIBCXXABI/" -v p5="$HERE/" -v p6="$OBJ/" \
	'index($0,p1)!=1 && index($0,p2)!=1 && index($0,p3)!=1 && index($0,p4)!=1 && index($0,p5)!=1 && index($0,p6)!=1' "$W/deps-abs.txt")"
[ -z "$others" ] || { echo "FAIL: disallowed header leaked into -MD:" >&2; echo "$others" >&2; exit 1; }

deps="$(otool -L "$OUT/libc++.1.dylib" | tail -n +2 | awk '{print $1}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$deps" = "/usr/lib/libSystem.B.dylib /usr/lib/libc++.1.dylib /usr/lib/libc++abi.dylib " ] || { echo "FAIL: unexpected otool -L: $deps" >&2; exit 1; }
otool -l "$OUT/libc++.1.dylib" | awk '$1=="cmd"{f=($2=="LC_REEXPORT_DYLIB"); next} f && $1=="name" && $2=="/usr/lib/libc++abi.dylib"{ok=1; exit} END{exit !ok}' || { echo "FAIL: libc++.1.dylib does not re-export /usr/lib/libc++abi.dylib" >&2; exit 1; }

python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" > "$W/avail.txt"
nm -gU "$CXXABI_OUT/libc++abi.dylib" | awk '{print $3}' >> "$W/avail.txt"
LC_ALL=C sort -u "$W/avail.txt" -o "$W/avail.txt"
nm -u "$OUT/libc++.1.dylib" | awk 'NF{print $NF}' | LC_ALL=C sort -u > "$W/imports.txt"
extra="$(LC_ALL=C comm -23 "$W/imports.txt" "$W/avail.txt")"
[ -z "$extra" ] || { echo "FAIL: unexpected imports not in libSystem.tbd or libc++abi.dylib:" >&2; echo "$extra" >&2; exit 1; }

nm -gU "$OUT/libc++.1.dylib" | awk '{print $3}' | LC_ALL=C sort -u > "$W/exports.txt"
for sym in __ZNSt3__112basic_stringIcNS_11char_traitsIcEENS_9allocatorIcEEED1Ev \
	__ZNSt3__15mutex4lockEv __ZNSt3__16thread4joinEv \
	__ZNSt3__118condition_variable4waitERNS_11unique_lockINS_5mutexEEE \
	__ZNSt3__16chrono12steady_clock3nowEv __ZNSt3__113random_deviceclEv \
	__ZNSt3__116generic_categoryEv __ZNSt3__112system_errorD1Ev \
	__ZNSt11logic_errorC1EPKc __ZNSt13runtime_errorC1EPKc; do
	grep -qxF "$sym" "$W/exports.txt" || { echo "FAIL: missing expected export $sym" >&2; exit 1; }
done
echo "built $OUT/libc++.1.dylib (${#OBJS[@]} objects, $(wc -l < "$W/imports.txt" | tr -d ' ') imports, $(wc -l < "$W/exports.txt" | tr -d ' ') exports)"

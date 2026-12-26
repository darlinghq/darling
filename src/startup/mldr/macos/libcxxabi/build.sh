#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the private arm64 libc++abi.dylib (libc++abi + libunwind + upstream cxa_demangle) with threads enabled against our private libSystem.
# Env: EXT (build-macos/dyld/ext), OUT (build-macos/cxx/out), SKIP_FETCH=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"; EXT="${EXT%/}"
OUT="${OUT:-$REPO/build-macos/cxx/out}"; OUT="${OUT%/}"
LS="$REPO/src/startup/mldr/macos/libsystem"
DYLD_PORT="$REPO/src/startup/mldr/macos/dyld-port"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"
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
# The real upstream demangler (header-only ItaniumDemangle.h) so __cxa_demangle matches Apple's libc++abi.
# Wide chars and locale are off: our private libc headers carry no wchar.h or xlocale.h, and the demangler uses neither.
clang "${CF[@]}" -x c++ -std=c++23 "${CXXI[@]}" "${CXXRT_ABI_FLAGS[@]}" -D_LIBCPP_HAS_NO_WIDE_CHARACTERS=1 -D_LIBCPP_HAS_NO_LOCALIZATION=1 "${SYSINC[@]}" \
	-MD -MF "$OBJ/demangle.d" -c "$ABI/src/cxa_demangle.cpp" -o "$OBJ/demangle.o" 2> "$OBJ/demangle.err" || { cat "$OBJ/demangle.err"; echo "FAIL demangle"; exit 1; }
OBJS+=("$OBJ/demangle.o")

# Link against our private libSystem.tbd only; -no_fixup_chains matches the in-launcher/private-root dylib format.
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libc++abi.dylib \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-L"$LS" -lSystem "${OBJS[@]}" -o "$OUT/libc++abi.dylib" 2> "$W/link.err" || { cat "$W/link.err"; echo "FAIL link libc++abi.dylib"; exit 1; }
codesign -s - -f "$OUT/libc++abi.dylib" 2> "$W/codesign.err" || { cat "$W/codesign.err" >&2; echo "FAIL codesign libc++abi.dylib" >&2; exit 1; }

# Verify clean-room headers (-MD), linkage (otool -L), imports (nm -u vs libSystem.tbd), and core exports.
rc=0
grep -l -F -e '.sdk/' ${SDK:+-e "$SDK/"} "$OBJ"/*.d > "$W/sdk-leak.txt" || rc=$?
if [ "$rc" = 0 ]; then
	echo "FAIL: Xcode SDK header leaked into -MD:" >&2; cat "$W/sdk-leak.txt" >&2; exit 1
elif [ "$rc" -ge 2 ]; then
	echo "FAIL: grep error scanning -MD files (rc=$rc)" >&2; exit 1
fi
cat "$OBJ"/*.d | tr ' \\' '\n\n' | grep '^/' | LC_ALL=C sort -u > "$W/deps-abs.txt"
others="$(awk -v p1="$LS/libc/include/" -v p2="$RES/" -v p3="$ABI/" -v p4="$UNW/" -v p5="$EXT/libcxx/" -v p6="$HERE/" -v p7="$OBJ/" \
	'index($0,p1)!=1 && index($0,p2)!=1 && index($0,p3)!=1 && index($0,p4)!=1 && index($0,p5)!=1 && index($0,p6)!=1 && index($0,p7)!=1' "$W/deps-abs.txt")"
[ -z "$others" ] || { echo "FAIL: disallowed header leaked into -MD:" >&2; echo "$others" >&2; exit 1; }

deps="$(otool -L "$OUT/libc++abi.dylib" | tail -n +2 | awk '{print $1}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$deps" = "/usr/lib/libSystem.B.dylib /usr/lib/libc++abi.dylib " ] || { echo "FAIL: unexpected otool -L: $deps" >&2; exit 1; }

python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort -u > "$W/tbd.txt"
nm -u "$OUT/libc++abi.dylib" | awk 'NF{print $NF}' | LC_ALL=C sort -u > "$W/imports.txt"
extra="$(LC_ALL=C comm -23 "$W/imports.txt" "$W/tbd.txt")"
[ -z "$extra" ] || { echo "FAIL: unexpected imports not in libSystem.tbd:" >&2; echo "$extra" >&2; exit 1; }

# The demangler may import only these libc symbols (plus runtime-internal ones resolved inside this dylib).
nm -u "$OBJ/demangle.o" | awk 'NF{print $NF}' | LC_ALL=C sort -u > "$W/demangle-imports.txt"
printf '%s\n' ___chkstk_darwin ___stack_chk_fail ___stack_chk_guard _abort _free _malloc _memchr _memcmp _memcpy _memmove _realloc _snprintf _strlen \
	__Unwind_Resume __ZSt9terminatev __ZTVN10__cxxabiv117__class_type_infoE __ZTVN10__cxxabiv120__si_class_type_infoE __ZdlPv \
	___cxa_begin_catch ___gxx_personality_v0 _abort_message | LC_ALL=C sort -u > "$W/demangle-allowed.txt"
extra="$(LC_ALL=C comm -23 "$W/demangle-imports.txt" "$W/demangle-allowed.txt")"
[ -z "$extra" ] || { echo "FAIL: demangler pulls unexpected imports:" >&2; echo "$extra" >&2; exit 1; }

nm -gU "$OUT/libc++abi.dylib" | awk '{print $3}' | LC_ALL=C sort -u > "$W/exports.txt"
for sym in ___cxa_throw ___cxa_begin_catch ___cxa_guard_acquire ___cxa_demangle __Unwind_Resume \
	__ZTISt9exception __ZTISt9bad_alloc __ZTISt8bad_cast __ZTISt10bad_typeid; do
	grep -qxF "$sym" "$W/exports.txt" || { echo "FAIL: missing expected export $sym" >&2; exit 1; }
done
echo "built $OUT/libc++abi.dylib (${#OBJS[@]} objects, $(wc -l < "$W/imports.txt" | tr -d ' ') imports, $(wc -l < "$W/exports.txt" | tr -d ' ') exports)"

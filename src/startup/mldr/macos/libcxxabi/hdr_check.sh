#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compiles all shared libc++abi and libunwind sources with threads enabled against our clean-room headers only (no SDK headers).
# Includes a mutation probe confirming deleting a required header declaration breaks the compile. Prints "hdr_check PASS".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
OUT="${OUT:-$REPO/build-macos/cxx/hdr_check}"
LS="$REPO/src/startup/mldr/macos/libsystem"
DYLD_PORT="$REPO/src/startup/mldr/macos/dyld-port"
SDK="${SDK-$(xcrun --sdk macosx --show-sdk-path 2>/dev/null || true)}"
SDK="${SDK%/}"
RES="$(clang -print-resource-dir)/include"
ABI="$EXT/libcxxabi"
UNW="$EXT/libunwind"
[ -d "$ABI/src" ] && [ -d "$UNW/libunwind/src" ] && [ -d "$EXT/libcxx/include" ] || { echo "FAIL: missing fetched sources in $EXT"; exit 2; }
# shellcheck source=../dyld-port/cxxrt-sources.sh
. "$DYLD_PORT/cxxrt-sources.sh"

compile_all() {
	local inc="$1" dest="$2"
	mkdir -p "$dest"
	rm -f "$dest"/*.o "$dest"/*.err "$dest"/*.d
	local sysinc=(-nostdinc -isystem "$inc" -isystem "$RES")
	local cxxi=(-nostdinc++ -isystem "$EXT/libcxx/include")
	local cf=(-arch arm64 -mmacosx-version-min=11.0 -O2 -fPIC -DNDEBUG -w "-D__OSX_AVAILABLE_STARTING(a,b)=")
	local fail=0 f std rc others
	for f in "${CXXRT_ABI_SRCS[@]}"; do
		clang "${cf[@]}" -x c++ -std=c++23 "${cxxi[@]}" "${CXXRT_ABI_FLAGS[@]}" "${sysinc[@]}" \
			-MD -MF "$dest/abi_$f.d" -c "$ABI/src/$f.cpp" -o "$dest/abi_$f.o" 2> "$dest/abi_$f.err" || { echo "FAIL abi/$f"; fail=1; }
	done
	for f in "${CXXRT_UNW_SRCS[@]}"; do
		case "$f" in
		*.c) std=(-x c -std=gnu11) ;;
		*.S) std=(-x assembler-with-cpp) ;;
		*) std=(-x c++ -std=c++23 "${cxxi[@]}") ;;
		esac
		clang "${cf[@]}" "${std[@]}" "${CXXRT_UNW_FLAGS[@]}" "${sysinc[@]}" \
			-MD -MF "$dest/unw_$f.d" -c "$UNW/libunwind/src/$f" -o "$dest/unw_$f.o" 2> "$dest/unw_$f.err" || { echo "FAIL unw/$f"; fail=1; }
	done
	[ "$fail" = 0 ] || return 1
	rc=0
	grep -l -F -e '.sdk/' ${SDK:+-e "$SDK/"} "$dest"/*.d > "$dest/sdk-leak.txt" || rc=$?
	if [ "$rc" = 0 ]; then
		echo "FAIL: Xcode SDK header leaked into -MD:"; cat "$dest/sdk-leak.txt"; return 1
	elif [ "$rc" -ge 2 ]; then
		echo "FAIL: grep error scanning -MD files for SDK leaks (rc=$rc)"; return 1
	fi
	others="$(tr ' \\' '\n\n' < <(cat "$dest"/*.d) | grep '^/' | sort -u | grep -v -F -e "$inc/" -e "$RES/" -e "$ABI/" -e "$UNW/" -e "$EXT/libcxx/" -e "$dest/" || true)"
	if [ -n "$others" ]; then
		echo "FAIL: headers from outside allowed trees leaked into -MD:"; echo "$others"; return 1
	fi
}

compile_all "$LS/libc/include" "$OUT/obj"
echo "ok: all ${#CXXRT_ABI_SRCS[@]} abi + ${#CXXRT_UNW_SRCS[@]} unwind sources compiled cleanly with threads ON and zero SDK/disallowed leaks"

MUT_DIR="$(mktemp -d "$OUT/mut.XXXXXX")"
trap 'rm -rf "$MUT_DIR"' EXIT
mkdir -p "$MUT_DIR/inc"
cp -R "$LS/libc/include/." "$MUT_DIR/inc/"
sed -i '' -e 's/int pthread_rwlock_rdlock/int __removed_pthread_rwlock_rdlock/' "$MUT_DIR/inc/pthread.h"
cmp -s "$MUT_DIR/inc/pthread.h" "$LS/libc/include/pthread.h" && { echo "FAIL: mutation changed nothing"; exit 1; }
if compile_all "$MUT_DIR/inc" "$MUT_DIR/obj" > "$MUT_DIR/mut.log" 2>&1; then
	echo "FAIL: mutation removing pthread_rwlock_rdlock survived hdr_check"
	exit 1
fi
grep -q 'pthread_rwlock_rdlock' "$MUT_DIR/obj"/*.err || { echo "FAIL: mutation failed for an unrelated reason:"; cat "$MUT_DIR/mut.log"; exit 1; }
echo "ok: mutation removing pthread_rwlock_rdlock failed hdr_check ($(grep -m1 '^FAIL ' "$MUT_DIR/mut.log" || echo "see err"))"
echo "hdr_check PASS"

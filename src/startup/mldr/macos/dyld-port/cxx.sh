#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests private libc++abi.dylib under the ported dyld: host differential, cross-image catch/RTTI, and 3 mutation probes.
# Env: OUT (build-macos/dyld/out), EXT (build-macos/dyld/ext), MUSL. Prints "cxx PASS".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
T="$OUT/test"
D="$OUT/cxx"
LS="$REPO/src/startup/mldr/macos/libsystem"
CXXABI_DIR="$REPO/src/startup/mldr/macos/libcxxabi"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
unset LS_TEST_HOOKS
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
[ -d "$EXT/libcxx/include" ] && [ -d "$EXT/libcxxabi/src" ] || { echo "FAIL: missing fetched sources in $EXT"; exit 2; }
OUT="$(cd "$OUT" && pwd -P)"
EXT="$(cd "$EXT" && pwd -P)"
T="$OUT/test"
D="$OUT/cxx"
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/cxxabi" "$D/root/usr/lib" "$D/root/app/lib" "$D/work" "$D/ref" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"

"$LS/build.sh" "$LS" "$D/ls"
OUT="$D/cxxabi" EXT="$EXT" SKIP_FETCH=1 "$CXXABI_DIR/build.sh"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
cp "$D/cxxabi/libc++abi.dylib" "$R/usr/lib/libc++abi.dylib"

CXXF=(-arch arm64 -O2 -std=c++17 -fexceptions -frtti -Wall -Wextra -nostdinc -nostdinc++ -isystem "$EXT/libcxx/include" -isystem "$LS/libc/include" -isystem "$RES" -D_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION=1)
LDF=(-nostdlib -Wl,-no_fixup_chains -L"$D/cxxabi" -lc++abi -L"$D/ls" -lSystem)
clang++ "${CXXF[@]}" -dynamiclib -install_name /app/lib/libcxx_lib.dylib "${LDF[@]}" "$HERE/cxx_lib.cpp" -o "$R/app/lib/libcxx_lib.dylib"
clang++ "${CXXF[@]}" -Wl,-e,_main "${LDF[@]}" "$HERE/cxx_main.cpp" -o "$R/app/cxx_main"
sign "$R/app/lib/libcxx_lib.dylib" "$R/app/cxx_main"

# D0 host differential from the exact same sources.
clang++ -arch arm64 -O2 -std=c++17 -fexceptions -frtti -dynamiclib -install_name "$D/ref/libcxx_lib.dylib" "$HERE/cxx_lib.cpp" -o "$D/ref/libcxx_lib.dylib"
clang++ -arch arm64 -O2 -std=c++17 -fexceptions -frtti "$HERE/cxx_main.cpp" -o "$D/ref/cxx_main"
sign "$D/ref/libcxx_lib.dylib" "$D/ref/cxx_main"
if ! (cd "$D/work" && limit env -i "$D/ref/cxx_main" "$D/ref/libcxx_lib.dylib" < /dev/null > "$D/ref.out" 2> "$D/ref.err"); then
	echo "FAIL: host ref failed:"; cat "$D/ref.err"; exit 1
fi
cmp -s "$D/ref.out" "$HERE/cxx_expected.txt" || { echo "FAIL: host ref differs from cxx_expected.txt:"; diff "$HERE/cxx_expected.txt" "$D/ref.out" || true; exit 1; }

run_t5() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/cxx_main" /app/lib/libcxx_lib.dylib < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" = 0 ] && cmp -s "$D/ours.out" "$D/ref.out" || { echo "cxx rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
run_t5 "$R" || { echo "FAIL: baseline cxx"; exit 1; }
echo "ok: single-thread exceptions, rethrow, nested dtor catch, cross-image catch, RTTI, statics, guards and bad_alloc match host and cxx_expected.txt"

trc=0
(cd "$D/work" && limit env -i "$T/launch" --root "$R" "$T/dyld" "$R/app/cxx_main" terminate < /dev/null > "$D/term.out" 2> "$D/term.err") || trc=$?
[ "$trc" = 134 ] && grep -qF 'terminating due to uncaught exception of type 8CrossErr' "$D/term.err" || {
	echo "FAIL: terminate rc=$trc (want 134):"; cat "$D/term.err"; exit 1; }
echo "ok: uncaught exception reaches std::terminate with mangled name and SIGABRT (rc=134)"

# Mutation 1: _dyld_find_unwind_sections returns false.
M1="$D/mut/unwind_false"
mkdir -p "$M1/src" "$M1/out" "$M1/root/usr/lib" "$M1/root/app/lib"
cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M1/src/"
cp -R "$LS/libc/." "$M1/src/libc/"
cp "$M1/src/libsystem_dl.c" "$M1/src/libsystem_dl.c.orig"
sed -i '' -e 's/_Bool r = ((_Bool (\*)(void \*, void \*))im_unwind_fn)(addr, info);/_Bool r = 0;/' "$M1/src/libsystem_dl.c"
cmp -s "$M1/src/libsystem_dl.c" "$M1/src/libsystem_dl.c.orig" && { echo "FAIL: mutation unwind_false changed nothing"; exit 1; }
"$M1/src/build.sh" "$M1/src" "$M1/out" > /dev/null
cp "$M1/out/libSystem.B.dylib" "$M1/root/usr/lib/"
cp "$D/cxxabi/libc++abi.dylib" "$M1/root/usr/lib/"
cp -R "$R/app/." "$M1/root/app/"
if run_t5 "$(cd "$M1/root" && pwd -P)" > "$D/mut/unwind_false.log" 2>&1; then echo "FAIL: mutation unwind_false survived"; exit 1; fi
grep -q 'uncaught exception of type i' "$D/mut/unwind_false.log" || { echo "FAIL: mutation unwind_false failed unexpectedly:"; cat "$D/mut/unwind_false.log"; exit 1; }
echo "ok: mutation 'unwind_false' is caught ($(head -1 "$D/mut/unwind_false.log" | cut -c1-100))"

# Helper: build mutated libc++abi.dylib from a scratch copy of libcxxabi/src.
mut_cxxabi() {
	local name="$1" file="$2" expr="$3" want_pat="$4" M="$D/mut/$1"
	mkdir -p "$M/ext/libcxxabi/include" "$M/ext/libcxxabi/src" "$M/cxxabi" "$M/root/usr/lib" "$M/root/app/lib"
	ln -sfn "$EXT/libcxx" "$M/ext/libcxx"
	ln -sfn "$EXT/libunwind" "$M/ext/libunwind"
	cp -R "$EXT/libcxxabi/include/." "$M/ext/libcxxabi/include/"
	cp -R "$EXT/libcxxabi/src/." "$M/ext/libcxxabi/src/"
	cp "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig"
	sed -i '' -e "$expr" "$M/ext/libcxxabi/src/$file"
	cmp -s "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	OUT="$M/cxxabi" EXT="$M/ext" SKIP_FETCH=1 "$CXXABI_DIR/build.sh" > /dev/null
	cp "$D/ls/libSystem.B.dylib" "$M/root/usr/lib/"
	cp "$M/cxxabi/libc++abi.dylib" "$M/root/usr/lib/"
	cp -R "$R/app/." "$M/root/app/"
	if run_t5 "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation $name survived"; exit 1; fi
	grep -qF "$want_pat" "$D/mut/$name.log" || { echo "FAIL: mutation $name failed unexpectedly:"; cat "$D/mut/$name.log"; exit 1; }
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-100))"
}
mut_cxxabi no_personality cxa_personality.cpp 's/return _URC_INSTALL_CONTEXT;/return _URC_CONTINUE_UNWIND;/g' 'unwind_phase2'
mut_cxxabi typeinfo_ptr_only private_typeinfo.cpp 's/return \*x == \*y;/return x == y;/g;s/return x == y || strcmp(x->name(), y->name()) == 0;/return x == y;/g' '8CrossErr'
echo "cxx PASS"

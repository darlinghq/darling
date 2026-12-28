#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests private libc++abi.dylib under the ported dyld: host differential, cross-image catch/RTTI, threaded races, and 7 mutation probes.
# Env: OUT (build-macos/dyld/out), EXT (build-macos/dyld/ext), MUSL. Prints "cxx PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../libsystem/libc/shared_cache.sh"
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
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
rm -f "$R/usr/lib/libc++abi.dylib"; cp "$D/cxxabi/libc++abi.dylib" "$R/usr/lib/libc++abi.dylib"

CXXF=(-arch arm64 -O2 -std=c++17 -fexceptions -frtti -Wall -Wextra -nostdinc -nostdinc++ -isystem "$EXT/libcxx/include" -isystem "$LS/libc/include" -isystem "$RES" -D_LIBCPP_HAS_NO_LIBRARY_ALIGNED_ALLOCATION=1)
LDF=(-nostdlib -Wl,-no_fixup_chains -L"$D/cxxabi" -lc++abi -L"$D/ls" -lSystem)
clang++ "${CXXF[@]}" -dynamiclib -install_name /app/lib/libcxx_lib.dylib "${LDF[@]}" "$HERE/cxx_lib.cpp" -o "$R/app/lib/libcxx_lib.dylib"
clang++ "${CXXF[@]}" -fasynchronous-unwind-tables -dynamiclib -install_name /app/lib/libcxx_dwarf.dylib "${LDF[@]}" "$HERE/cxx_dwarf_lib.cpp" -o "$R/app/lib/libcxx_dwarf.dylib"
otool -l "$R/app/lib/libcxx_dwarf.dylib" | grep -q 'sectname __eh_frame' || { echo "FAIL: libcxx_dwarf.dylib lacks __eh_frame"; exit 1; }
clang++ "${CXXF[@]}" -Wl,-e,_main "${LDF[@]}" "$HERE/cxx_main.cpp" -o "$R/app/cxx_main"
clang++ "${CXXF[@]}" -Wl,-e,_main "${LDF[@]}" "$HERE/cxx_threads_main.cpp" -o "$R/app/cxx_threads_main"
sign "$R/app/lib/libcxx_lib.dylib" "$R/app/lib/libcxx_dwarf.dylib" "$R/app/cxx_main" "$R/app/cxx_threads_main"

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
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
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
rm -f "$M1/root/usr/lib/libSystem.B.dylib"; cp "$M1/out/libSystem.B.dylib" "$M1/root/usr/lib/"
rm -f "$M1/root/usr/lib/libc++abi.dylib"; cp "$D/cxxabi/libc++abi.dylib" "$M1/root/usr/lib/"
rm -rf "$M1/root/app"; cp -R "$R/app/." "$M1/root/app/"
if run_t5 "$(cd "$M1/root" && pwd -P)" > "$D/mut/unwind_false.log" 2>&1; then echo "FAIL: mutation unwind_false survived"; exit 1; fi
grep -q 'uncaught exception of type i' "$D/mut/unwind_false.log" || { echo "FAIL: mutation unwind_false failed unexpectedly:"; cat "$D/mut/unwind_false.log"; exit 1; }
echo "ok: mutation 'unwind_false' is caught ($(head -1 "$D/mut/unwind_false.log" | cut -c1-100))"

# Helper: build mutated libc++abi.dylib from a scratch copy of libcxxabi/src.
mut_cxxabi() {
	local name="$1" file="$2" expr="$3" want_pat="$4" M="$D/mut/$1"
	mkdir -p "$M/ext/libcxxabi/include" "$M/ext/libcxxabi/src" "$M/cxxabi" "$M/root/usr/lib" "$M/root/app/lib"
	ln -sfn "$EXT/libcxx" "$M/ext/libcxx"
	ln -sfn "$EXT/libunwind" "$M/ext/libunwind"
	copy_tree "$EXT/libcxxabi/include" "$M/ext/libcxxabi/include"
	copy_tree "$EXT/libcxxabi/src" "$M/ext/libcxxabi/src"
	cp "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig"
	sed -i '' -e "$expr" "$M/ext/libcxxabi/src/$file"
	cmp -s "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	OUT="$M/cxxabi" EXT="$M/ext" SKIP_FETCH=1 "$CXXABI_DIR/build.sh" > /dev/null
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/usr/lib/libc++abi.dylib"; cp "$M/cxxabi/libc++abi.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	if run_t5 "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation $name survived"; exit 1; fi
	grep -qF "$want_pat" "$D/mut/$name.log" || { echo "FAIL: mutation $name failed unexpectedly:"; cat "$D/mut/$name.log"; exit 1; }
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-100))"
}
mut_cxxabi no_personality cxa_personality.cpp 's/return _URC_INSTALL_CONTEXT;/return _URC_CONTINUE_UNWIND;/g' 'unwind_phase2'
mut_cxxabi typeinfo_ptr_only private_typeinfo.cpp 's/return \*x == \*y;/return x == y;/g;s/return x == y || strcmp(x->name(), y->name()) == 0;/return x == y;/g' '8CrossErr'

# T6: threaded exceptions, fresh-dlopen concurrent throw, dynamic DwarfFDECache resize/iteration (wrlock), TLV dtor on thread exit, slow static guard race.
TH_WANT="threads: exc 1 dl 1 dwarf 1 tls 8 slow 1/1"
run_t6() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/cxx_threads_main" /app/lib/libcxx_lib.dylib /app/lib/libcxx_dwarf.dylib < /dev/null > "$D/t6.out" 2> "$D/t6.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && [ "$(cat "$D/t6.out")" = "$TH_WANT" ] || { echo "cxx_threads rc=$rc: $(tr '\n' '|' < "$D/t6.out") $(head -c 150 "$D/t6.err")"; return 1; }
}
run_t6 "$R" || { echo "FAIL: baseline cxx_threads"; exit 1; }
echo "ok: 8x2000 throws, concurrent fresh-dlopen throw, dynamic DwarfFDECache resize/iterate, TLV dtor + active exception, slow 50ms static guard race"

# T6 mutation helper for libSystem.B.dylib.
mut_ls_t6() {
	local name="$1" file="$2" expr="$3" want_pat="$4" tries="${5:-1}" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app/lib"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out" > /dev/null
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/usr/lib/libc++abi.dylib"; cp "$D/cxxabi/libc++abi.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	local mroot i
	mroot="$(cd "$M/root" && pwd -P)"
	for i in $(seq 1 "$tries"); do
		if ! run_t6 "$mroot" > "$D/mut/$name.log" 2>&1; then
			if grep -Eq "$want_pat" "$D/mut/$name.log"; then
				echo "ok: mutation '$name' caught on run $i/$tries ($(head -1 "$D/mut/$name.log" | cut -c1-100))"
				return 0
			fi
			echo "FAIL: mutation '$name' failed unexpectedly on run $i/$tries:"; cat "$D/mut/$name.log"
			return 1
		fi
	done
	echo "FAIL: mutation '$name' survived $tries runs"
	return 1
}
mut_ls_t6 guard_mach_zero libsystem_pthread.c 's/return libsystem_thread_mach_port(t);/return 0;/' 'recursive initialization' 1

# T6 mutation 2/3: mutate libc++abi sources and run cxx_threads up to N tries.
mut_cxxabi_t6() {
	local name="$1" file="$2" expr="$3" want_pat="$4" tries="$5" M="$D/mut/$1"
	mkdir -p "$M/ext/libcxxabi/include" "$M/ext/libcxxabi/src" "$M/cxxabi" "$M/root/usr/lib" "$M/root/app/lib"
	ln -sfn "$EXT/libcxx" "$M/ext/libcxx"
	ln -sfn "$EXT/libunwind" "$M/ext/libunwind"
	copy_tree "$EXT/libcxxabi/include" "$M/ext/libcxxabi/include"
	copy_tree "$EXT/libcxxabi/src" "$M/ext/libcxxabi/src"
	cp "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig"
	sed -i '' -e "$expr" "$M/ext/libcxxabi/src/$file"
	cmp -s "$M/ext/libcxxabi/src/$file" "$M/ext/libcxxabi/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	OUT="$M/cxxabi" EXT="$M/ext" SKIP_FETCH=1 "$CXXABI_DIR/build.sh" > /dev/null
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/usr/lib/libc++abi.dylib"; cp "$M/cxxabi/libc++abi.dylib" "$M/root/usr/lib/"
	rm -rf "$M/root/app"; cp -R "$R/app/." "$M/root/app/"
	local mroot i
	mroot="$(cd "$M/root" && pwd -P)"
	for i in $(seq 1 "$tries"); do
		if ! run_t6 "$mroot" > "$D/mut/$name.log" 2>&1; then
			if grep -Eq "$want_pat" "$D/mut/$name.log"; then
				echo "ok: mutation '$name' caught on run $i/$tries ($(head -1 "$D/mut/$name.log" | cut -c1-100))"
				return 0
			fi
			echo "FAIL: mutation '$name' failed unexpectedly on run $i/$tries:"; cat "$D/mut/$name.log"
			return 1
		fi
	done
	echo "FAIL: mutation '$name' survived $tries runs"
	return 1
}
mut_cxxabi_t6 exc_globals_shared cxa_exception_storage.cpp 's/static thread_local __cxa_eh_globals eh_globals;/static __cxa_eh_globals eh_globals;/' 'exc 0|rc=134|rc=139' 10
mut_cxxabi_t6 guard_nolock cxa_guard_impl.h 's/LockGuard g("__cxa_guard_acquire");/(void)0;/' 'slow ([^1]|1[^/]|1/[^1])|rc=134|rc=142' 5

# T6 mutation 4: rwlock no-op across up to 20 runs (catches concurrent DwarfFDECache wrlock race).
mut_ls_t6 rwlock_noop libsystem_pthread.c 's/libsystem_lock(&rw->word);/return 0;/g' 'dwarf 0|rc=134|rc=139' 20
echo "cxx PASS"

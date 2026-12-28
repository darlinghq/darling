#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests private libc++.1.dylib under the ported dyld: host differential, LC_REEXPORT_DYLIB, threaded runtime, and 4 mutation probes.
# Env: OUT (build-macos/dyld/out), EXT (build-macos/dyld/ext), MUSL. Prints "libcxx PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../libsystem/libc/shared_cache.sh"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
EXT="${EXT:-$REPO/build-macos/dyld/ext}"
LS="$REPO/src/startup/mldr/macos/libsystem"
LIBCXX_DIR="$REPO/src/startup/mldr/macos/libcxx"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
unset LS_TEST_HOOKS
[ -x "$OUT/test/launch" ] && [ -x "$OUT/test/dyld" ] || { echo "FAIL: $OUT/test/launch and $OUT/test/dyld are missing; run run.sh"; exit 2; }
[ -d "$EXT/libcxx/include" ] && [ -d "$EXT/libcxx/src" ] && [ -d "$EXT/libcxxabi/src" ] || { echo "FAIL: missing fetched sources in $EXT"; exit 2; }
OUT="$(cd "$OUT" && pwd -P)"
EXT="$(cd "$EXT" && pwd -P)"
if [ -d "$MUSL" ]; then MUSL="$(cd "$MUSL" && pwd -P)"; fi
T="$OUT/test"
D="$OUT/libcxx"
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/cxx" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/ref" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"

"$LS/build.sh" "$LS" "$D/ls"
OUT="$D/cxx" CXXABI_OUT="$D/cxx" EXT="$EXT" SKIP_FETCH=1 "$LIBCXX_DIR/build.sh"
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
rm -f "$R/usr/lib/libc++abi.dylib"; cp "$D/cxx/libc++abi.dylib" "$R/usr/lib/libc++abi.dylib"
rm -f "$R/usr/lib/libc++.1.dylib"; cp "$D/cxx/libc++.1.dylib" "$R/usr/lib/libc++.1.dylib"

# Link guest against -lc++.1 ONLY (not -lc++abi) to prove LC_REEXPORT_DYLIB.
CXXF=(-arch arm64 -O2 -std=c++23 -fexceptions -frtti -fno-aligned-allocation -Wall -Wextra
	-nostdinc -nostdinc++ -isystem "$LIBCXX_DIR" -isystem "$EXT/libcxx/include" -isystem "$LS/libc/include" -isystem "$RES")
LDF=(-nostdlib -Wl,-no_fixup_chains -Wl,-e,_main -L"$D/cxx" -lc++.1 -L"$D/ls" -lSystem)
clang++ "${CXXF[@]}" "${LDF[@]}" "$HERE/libcxx_main.cpp" -o "$R/app/libcxx_main"
sign "$R/app/libcxx_main"

# D0 host differential from the exact same source.
clang++ -arch arm64 -O2 -std=c++23 -fexceptions -frtti "$HERE/libcxx_main.cpp" -o "$D/ref/libcxx_main"
sign "$D/ref/libcxx_main"
if ! (cd "$D/work" && limit env -i "$D/ref/libcxx_main" < /dev/null > "$D/ref.out" 2> "$D/ref.err"); then
	echo "FAIL: host ref failed:"; cat "$D/ref.out" "$D/ref.err"; exit 1
fi
cmp -s "$D/ref.out" "$HERE/libcxx_expected.txt" || { echo "FAIL: host ref differs from libcxx_expected.txt:"; diff "$HERE/libcxx_expected.txt" "$D/ref.out" || true; exit 1; }

run_guest() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/libcxx_main" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && cmp -s "$D/ours.out" "$D/ref.out" || { echo "libcxx rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
run_guest "$R" || { echo "FAIL: baseline libcxx"; exit 1; }
echo "ok: strings, vectors, stdexcept, system_error, charconv, vocab, pmr, threads, barrier, atomic wait, chrono, random_device match host"

# Mutation 1: drop -Wl,-reexport_library -> linking -lc++.1 alone must fail.
M1="$D/mut/no_reexport_abi"
mkdir -p "$M1"
rm -f "$M1/libcxx_main" "$M1/libc++.1.dylib" "$M1/link.log"
clang -arch arm64 -mmacosx-version-min=11.0 -dynamiclib -nostdlib \
	-install_name /usr/lib/libc++.1.dylib \
	-Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache \
	-L"$D/ls" -lSystem "$D/cxx/libc++abi.dylib" "$D/cxx/libcxx-build/obj"/*.o -o "$M1/libc++.1.dylib"
if clang++ "${CXXF[@]}" -nostdlib -Wl,-no_fixup_chains -Wl,-e,_main -L"$M1" -lc++.1 -L"$D/ls" -lSystem "$HERE/libcxx_main.cpp" -o "$M1/libcxx_main" > "$M1/link.log" 2>&1; then
	echo "FAIL: mutation no_reexport_abi survived"; exit 1
fi
grep -qF 'Undefined symbols' "$M1/link.log" && grep -Eq '__cxa_|__ZTISt|logic_error|runtime_error' "$M1/link.log" || { echo "FAIL: mutation no_reexport_abi failed unexpectedly:"; cat "$M1/link.log"; exit 1; }
echo "ok: mutation 'no_reexport_abi' is caught (link fails without LC_REEXPORT_DYLIB)"

# Helper for libSystem mutations.
mut_ls() {
	local name="$1" rel="$2" expr="$3" want_pat="$4" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$rel" "$M/src/$rel.orig"
	sed -i '' -e "$expr" "$M/src/$rel"
	cmp -s "$M/src/$rel" "$M/src/$rel.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out" > /dev/null
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/usr/lib/libc++abi.dylib"; cp "$D/cxx/libc++abi.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/usr/lib/libc++.1.dylib"; cp "$D/cxx/libc++.1.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/app/libcxx_main"; cp "$R/app/libcxx_main" "$M/root/app/"
	if run_guest "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation $name survived"; exit 1; fi
	grep -Eq "$want_pat" "$D/mut/$name.log" || { echo "FAIL: mutation $name failed unexpectedly:"; cat "$D/mut/$name.log"; exit 1; }
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mut_ls steady_clock_flat libc/glue/glue.c 's/tp->tv_sec = (time_t)(ticks \/ freq);/tp->tv_sec = 0; ticks = 0;/' 'thr [01] [01] [01] [01] [01] [01] 0 |rc=142'
mut_ls strerror_r_broken libc/glue/strerror.c 's/memcpy(buf, table\[e\], len + 1);/buf[0] = 0;/' 'err 1 1 0 '

# Mutation 4: barrier __arrive returns true immediately -> barrier phase invariant fails.
M4="$D/mut/barrier_noop"
mkdir -p "$M4/ext/libcxx/src" "$M4/out" "$M4/root/usr/lib" "$M4/root/app"
ln -sfn "$EXT/libcxx/include" "$M4/ext/libcxx/include"
ln -sfn "$EXT/libcxxabi" "$M4/ext/libcxxabi"
copy_tree "$EXT/libcxx/src" "$M4/ext/libcxx/src"
cp "$M4/ext/libcxx/src/barrier.cpp" "$M4/ext/libcxx/src/barrier.cpp.orig"
sed -i '' -e 's/bool __arrive(__barrier_phase_t __old_phase) {/bool __arrive(__barrier_phase_t __old_phase) { return true;/' "$M4/ext/libcxx/src/barrier.cpp"
cmp -s "$M4/ext/libcxx/src/barrier.cpp" "$M4/ext/libcxx/src/barrier.cpp.orig" && { echo "FAIL: mutation barrier_noop changed nothing"; exit 1; }
OUT="$M4/out" CXXABI_OUT="$D/cxx" EXT="$M4/ext" SKIP_FETCH=1 "$LIBCXX_DIR/build.sh" > /dev/null
rm -f "$M4/root/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$M4/root/usr/lib/"
rm -f "$M4/root/usr/lib/libc++abi.dylib"; cp "$D/cxx/libc++abi.dylib" "$M4/root/usr/lib/"
rm -f "$M4/root/usr/lib/libc++.1.dylib"; cp "$M4/out/libc++.1.dylib" "$M4/root/usr/lib/"
rm -f "$M4/root/app/libcxx_main"; cp "$R/app/libcxx_main" "$M4/root/app/"
m4_caught=0
for i in $(seq 1 10); do
	if ! run_guest "$(cd "$M4/root" && pwd -P)" > "$D/mut/barrier_noop.log" 2>&1; then
		if grep -Eq 'thr [01] [01] [01] [01] [01] 0 ' "$D/mut/barrier_noop.log"; then
			echo "ok: mutation 'barrier_noop' caught on run $i/10 ($(head -1 "$D/mut/barrier_noop.log" | cut -c1-110))"
			m4_caught=1; break
		fi
		echo "FAIL: mutation barrier_noop failed unexpectedly:"; cat "$D/mut/barrier_noop.log"; exit 1
	fi
done
[ "$m4_caught" = 1 ] || { echo "FAIL: mutation 'barrier_noop' survived 10 runs"; exit 1; }
echo "libcxx PASS"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests clock_gettime, strerror_r, and arc4random in the private libSystem with 3 mutation probes. Prints "libcxx_sys PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/libcxx_sys"
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
unset LS_TEST_HOOKS
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
OUT="$(cd "$OUT" && pwd -P)"
T="$OUT/test"
D="$OUT/libcxx_sys"
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"

"$LS/build.sh" "$LS" "$D/ls"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || { echo "FAIL: dylib exports differ from libSystem.tbd"; exit 1; }
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
clang -arch arm64 -O2 -Wall -Wextra -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/libcxx_sys_main.c" -o "$R/app/libcxx_sys_main"
sign "$R/app/libcxx_sys_main"

WANT="sys: real 1 mono 1 bad 1 err 1 thr 1 rng 1"
check_one() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/libcxx_sys_main" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$WANT" ] || { echo "libcxx_sys rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
check_one "$R" || { echo "FAIL: baseline libcxx_sys"; exit 1; }
echo "ok: clock_gettime, strerror_r (single + 4-thread), and arc4random pass"

mut_probe() {
	local name="$1" rel="$2" expr="$3" want_pat="$4" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$rel" "$M/src/$rel.orig"
	sed -i '' -e "$expr" "$M/src/$rel"
	cmp -s "$M/src/$rel" "$M/src/$rel.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out" > /dev/null
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/app/libcxx_sys_main"; cp "$R/app/libcxx_sys_main" "$M/root/app/"
	if check_one "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation $name survived"; exit 1; fi
	grep -Eq "$want_pat" "$D/mut/$name.log" || { echo "FAIL: mutation $name failed unexpectedly:"; cat "$D/mut/$name.log"; exit 1; }
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mut_probe clock_monotonic_zero libc/glue/glue.c 's/tp->tv_sec = (time_t)(ticks \/ freq);/tp->tv_sec = 0; ticks = 0;/' 'mono 0'
mut_probe strerror_r_always_zero libc/glue/strerror.c 's/return EINVAL;/return 0;/' 'err 0'
mut_probe arc4random_const libc/glue/glue.c 's/return v;/return 0x12345678U;/' 'rng 0'
echo "libcxx_sys PASS"

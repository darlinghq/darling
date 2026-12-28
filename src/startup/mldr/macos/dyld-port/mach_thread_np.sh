#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests pthread_mach_thread_np in the private libSystem with a return-zero mutation probe. Prints "mach_thread_np PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/mach_thread_np"
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
unset LS_TEST_HOOKS
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
"$LS/build.sh" "$LS" "$D/ls"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || { echo "FAIL: dylib exports differ from libSystem.tbd"; exit 1; }
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
clang -arch arm64 -O2 -Wall -Wextra -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/mach_thread_np_main.c" -o "$R/app/mach_thread_np_main"
sign "$R/app/mach_thread_np_main"

WANT="main 1 match 1 distinct 1 bad 1 exit 1 churn 1"
check_one() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/mach_thread_np_main" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$WANT" ] || { echo "mach_thread_np rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
check_one "$R" || { echo "FAIL: baseline mach_thread_np"; exit 1; }
echo "ok: non-zero, stable, distinct across 4 threads, cross-thread lookup, bad/NULL/joined handle, pthread_exit, 300 churn cycles"

M="$D/mut/returns_zero"
mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
cp -R "$LS/libc/." "$M/src/libc/"
cp "$M/src/libsystem_pthread.c" "$M/src/libsystem_pthread.c.orig"
sed -i '' -e 's/return libsystem_thread_mach_port(t);/return 0;/' "$M/src/libsystem_pthread.c"
cmp -s "$M/src/libsystem_pthread.c" "$M/src/libsystem_pthread.c.orig" && { echo "FAIL: mutation changed nothing"; exit 1; }
"$M/src/build.sh" "$M/src" "$M/out"
rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
rm -f "$M/root/app/mach_thread_np_main"; cp "$R/app/mach_thread_np_main" "$M/root/app/"
if check_one "$(cd "$M/root" && pwd -P)" > "$D/mut/returns_zero.log" 2>&1; then echo "FAIL: mutation survived"; exit 1; fi
echo "ok: mutation 'returns_zero' is caught ($(head -1 "$D/mut/returns_zero.log" | cut -c1-110))"
echo "mach_thread_np PASS"

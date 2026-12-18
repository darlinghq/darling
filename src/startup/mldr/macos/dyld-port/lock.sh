#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Locks: host unit test of libsystem_lock.c, its constants against a black-box probe of the syscalls, two guest threads in dyld's
# global lock, and mutation probes. Needs run.sh's $OUT/test. Prints "lock PASS". Env: OUT, MUSL.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/lock"
LS="$REPO/src/startup/mldr/macos/libsystem"
export LS_TEST_HOOKS=1 # the guest starts its threads through the test-only exports
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 40; exec @ARGV' -- "$@"; }
mkdir -p "$D/mut" "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }

unit() { # lock source: builds and runs the host unit test; nonzero on failure or timeout
	clang -arch arm64 -O2 -Wall "$HERE/lock_unit.c" "$1" -o "$D/lock_unit" && limit "$D/lock_unit" > "$D/unit.out" 2>&1
}
echo "== host unit test"
unit "$LS/libsystem_lock.c" || { echo "FAIL: $(cat "$D/unit.out")"; exit 1; }
echo "ok: 4 threads x 1e6 increments under the word lock total exactly, the recursive lock excludes and counts depth ($(cat "$D/unit.out"))"

echo "== numbers and operation codes against what the syscalls do"
clang -arch arm64 -O2 -Wall "$HERE/ulock_obs.c" -o "$D/ulock_obs"
limit "$D/ulock_obs" > "$D/ulock_obs.out"
cat > "$D/consts.c" <<'C'
#include <stdio.h>
#include "libsystem_lock.c"
int main(void)
{
	printf("wait syscall=%d wake syscall=%d\nwait op=%d\nno-errno flag=0x%x\nwake-all flag=0x%x\n", SYS_ULOCK_WAIT2, SYS_ULOCK_WAKE, UL_COMPARE_AND_WAIT, ULF_NO_ERRNO, ULF_WAKE_ALL);
	return 0;
}
C
clang -arch arm64 -I"$LS" "$D/consts.c" -o "$D/consts" && "$D/consts" > "$D/consts.out"
cmp -s "$D/consts.out" "$D/ulock_obs.out" || { echo "FAIL: libsystem_lock.c constants differ from what the probe observed"; diff "$D/ulock_obs.out" "$D/consts.out"; exit 1; }
echo "ok: syscall numbers (public <sys/syscall.h>), the wait operation, the no-errno flag and the wake-all flag in libsystem_lock.c equal what ulock_obs.c finds by calling the syscalls and watching them block, return and wake"

echo "== two guest threads in dyld's global lock (the one libSystem hands dyld in the helper table)"
RES="$(clang -print-resource-dir)/include"
"$LS/build.sh" "$LS" "$D/ls"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
mkdir -p "$R/app/lib"
for i in $(seq 0 15); do
	clang -arch arm64 -O2 -ffreestanding -fno-builtin -nostdlib -dynamiclib -Wl,-no_fixup_chains -Wl,-not_for_dyld_shared_cache -install_name "/app/lib/libLK$i.dylib" -L"$LS" -lSystem "$HERE/lock_lib.c" -o "$R/app/lib/libLK$i.dylib"
	sign "$R/app/lib/libLK$i.dylib"
done
clang -arch arm64 -O2 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/lock_guest.c" -o "$R/app/lock_guest"
sign "$R/app/lock_guest"
guest() { # dyld root: runs the guest, rc in $rc
	rc=0; (cd "$D/work" && limit env -i "$T/launch" --root "$2" "$1" "$2/app/lock_guest" < /dev/null > "$D/g.out" 2> "$D/g.err") || rc=$?
}
guest "$T/dyld" "$R"
[ "$rc" = 0 ] && [ "$(cat "$D/g.out")" = "failed loads: 0 0" ] || { echo "FAIL: rc=$rc $(cat "$D/g.out") $(head -c 200 "$D/g.err")"; exit 1; }
echo "ok: 2 threads load, call and unload the same 16 dylibs, four rounds, in the same order: no failed load, no crash"
echo "== mutation probes"
mutate() { # name sed-expression: edits a copy of libsystem_lock.c; the unit test must fail
	cp "$LS/libsystem_lock.c" "$D/mut/$1.c"
	sed -i '' -e "$2" "$D/mut/$1.c"
	cmp -s "$D/mut/$1.c" "$LS/libsystem_lock.c" && { echo "FAIL: mutation $1 changed nothing"; exit 1; }
	if unit "$D/mut/$1.c"; then echo "FAIL: mutation '$1' survived"; exit 1; fi
	echo "ok: mutation '$1' is caught ($(head -1 "$D/unit.out" | cut -c1-80)${rc:+})"
}
mutate lock_noop 's/^\tif (__atomic_compare_exchange_n(w, &c, 1, 0, __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return;/\treturn;/'
mutate unlock_without_wake 's/libsystem_wake_word(w, 0);/(void)0;/'
mutate recursion_not_counted 's/{ l->depth++; return; }/return;/'
gmutate() { # name file sed-expression: a libSystem built with the change; the guest must fail in one of 30 runs
	local M="$D/gmut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app/lib"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$2" "$M/src/$2.orig"
	sed -i '' -e "$3" "$M/src/$2"
	cmp -s "$M/src/$2" "$M/src/$2.orig" && { echo "FAIL: mutation $1 changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"; cp -R "$R/app/." "$M/root/app/"
	local root; root="$(cd "$M/root" && pwd -P)" bad=0
	for _ in $(seq 1 30); do guest "$T/dyld" "$root"; [ "$rc" = 0 ] && [ "$(cat "$D/g.out")" = "failed loads: 0 0" ] || { bad=1; break; }; done
	[ "$bad" = 1 ] || { echo "FAIL: mutation '$1' survived 30 runs"; exit 1; }
	echo "ok: mutation '$1' is caught (rc=$rc $(head -c 60 "$D/g.out" | tr '\n' ' '))"
}
mkdir -p "$D/gmut"
gmutate dyld_lock_noop libsystem_dyld.c 's/^\thelpers.lock = dyld_lock_acquire;/\thelpers.lock = lock_noop;/;s/^\thelpers.unlock = dyld_lock_release;/\thelpers.unlock = lock_noop;/;s/^static void dyld_lock_acquire(void)/static void lock_noop(void) {}\n&/'
gmutate dlclose_unlocked libsystem_dl.c '/^int dlclose/,/^}/{/libsystem_dyld_lock/d;/libsystem_dyld_unlock/d;}'
echo "lock PASS"

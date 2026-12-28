#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Tests pthread_rwlock_* in the private libSystem with stress, writer-progress and mutation probes. Prints "rwlock PASS".
set -euo pipefail
exec 3>&2 # the kill check reports here: mutation runs redirect stderr
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/rwlock"
LS="$REPO/src/startup/mldr/macos/libsystem"
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 20; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work" "$D/mut"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
"$LS/build.sh" "$LS" "$D/ls"
[ "$(nm -gU "$D/ls/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ] || { echo "FAIL: dylib exports differ from libSystem.tbd"; exit 1; }
rm -f "$R/usr/lib/libSystem.B.dylib"; cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
clang -arch arm64 -O2 -Wall -Wextra -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$HERE/rwlock_main.c" -o "$R/app/rwlock_main"
sign "$R/app/rwlock_main"

WANT="single: rd 0 wr_under_rd 16 des_rd 16 un_rd 0 wr 0 rd_under_wr 16 wr_under_wr 16 des_wr 16 no_un 1 un_wr 0 un_free 1 des_free 0 wait_tryrd 16 wait_des 16
foreign: 22 22 22 22 22 22 (EINVAL 22)
stress: torn 0 overlap 0 max_writers 1
progress: ok 1"
check_one() {
	local root="$1" rc=0
	(cd "$D/work" && limit env -i "$T/launch" --root "$root" "$T/dyld" "$root/app/rwlock_main" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
	[ "$rc" != 137 ] || { echo "FAIL: guest killed (rc 137), not a verdict" >&3; exit 6; }
	[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$WANT" ] || { echo "rwlock rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 150 "$D/ours.err")"; return 1; }
}
check_one "$R" || { echo "FAIL: baseline rwlock"; exit 1; }
echo "ok: single, foreign-init EINVAL, 4R+2W 200k stress, writer-progress all pass"

mutate() { # name file sed-expression [expect-build-fail]
	local name="$1" file="$2" expr="$3" bfail="${4:-0}" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	if ! "$M/src/build.sh" "$M/src" "$M/out" > "$D/mut/$name.build" 2>&1; then
		[ "$bfail" = 1 ] && { echo "ok: mutation '$name' failed to build with export removed"; return 0; }
		echo "FAIL: mutation $name failed to build unexpectedly"; cat "$D/mut/$name.build"; exit 1
	fi
	if [ "$bfail" = 1 ]; then
		if [ "$(nm -gU "$M/out/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')" = "$(python3 -I "$LS/tbd_symbols.py" "$LS/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')" ]; then
			echo "FAIL: mutation '$name' still matched libSystem.tbd exports"; exit 1
		fi
		rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
		rm -f "$M/root/app/rwlock_main"; cp "$R/app/rwlock_main" "$M/root/app/"
		if check_one "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then
			echo "FAIL: mutation '$name' survived guest run"; exit 1
		fi
		echo "ok: mutation '$name' caught by tbd parity and guest run ($(head -1 "$D/mut/$name.log" | cut -c1-80))"
		return 0
	fi
	rm -f "$M/root/usr/lib/libSystem.B.dylib"; cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	rm -f "$M/root/app/rwlock_main"; cp "$R/app/rwlock_main" "$M/root/app/"
	if check_one "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-110))"
}
mutate rdlock_skips_writer_check libsystem_pthread.c 's/while (rw->readers < 0 || rw->writers_waiting > 0)/while (0)/'
mutate unlock_skips_wake libsystem_pthread.c 's/libsystem_wake_word(&rw->seq, 1);//'
mutate reader_prefers libsystem_pthread.c 's/rw->readers < 0 || rw->writers_waiting > 0/rw->readers < 0/g'
mutate foreign_init_accepted libsystem_pthread.c 's/return __atomic_load_n(&rw->word, __ATOMIC_RELAXED) > 2;/return 0;/'
mutate tbd_missing_rwlock libSystem.tbd 's/_pthread_rwlock_wrlock, //' 1
echo "rwlock PASS"

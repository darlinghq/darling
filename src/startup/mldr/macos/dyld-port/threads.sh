#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Threads through the launcher's thread service: a guest starts a thread, an lldb check shows the guest entry under the host's _pthread_start,
# and mutation probes. Needs run.sh's $OUT/test/{launch,dyld}. Env: OUT, MUSL. Prints "threads PASS".
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/dyld/out}"
T="$OUT/test"
D="$OUT/threads" # only ever written, never deleted: every output below is overwritten in place
LS="$REPO/src/startup/mldr/macos/libsystem"
export LS_TEST_HOOKS=1 # the probes below use the test-only exports
export MUSL="${MUSL:-$REPO/build-macos/musl}"
[ -x "$T/launch" ] && [ -x "$T/dyld" ] || { echo "FAIL: $T/launch and $T/dyld are missing; run run.sh"; exit 2; }
limit() { perl -e 'alarm 40; exec @ARGV' -- "$@"; }
mkdir -p "$D/ls" "$D/root/usr/lib" "$D/root/app" "$D/work"
R="$(cd "$D/root" && pwd -P)"
sign() { codesign -s - -f "$@" 2> /dev/null; }
RES="$(clang -print-resource-dir)/include"
guest() { # name source...: a guest linked against the private libSystem
	local n="$1"; shift
	clang -arch arm64 -O1 -Wall -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$D/ls" -lSystem "$@" -o "$R/app/$n"
	sign "$R/app/$n"
}
"$LS/build.sh" "$LS" "$D/ls"
cp "$D/ls/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
guest thr_probe "$HERE/thr_probe.c"
echo "ok: built the private root and the thread probe"

rc=0
run() { # launcher root args...: stdout in ours.out
	local l="$1" root="$2"; shift 2; rc=0
	(cd "$D/work" && limit env -i "$l" --root "$root" "$T/dyld" "$root/app/thr_probe" "$@" < /dev/null > "$D/ours.out" 2> "$D/ours.err") || rc=$?
}
want="$(printf 'joined 7\nwritten by the thread: 42\ntpidrro differs: yes\nthread registered: yes\nmain registered: yes')"
check() { # launcher root: nonzero when the plain run is not as wanted
	run "$1" "$2"
	[ "$rc" = 0 ] && [ "$(cat "$D/ours.out")" = "$want" ] || { echo "plain run rc=$rc: $(tr '\n' '|' < "$D/ours.out") $(head -c 200 "$D/ours.err")"; return 1; }
}
echo "== a thread started through the service"
check "$T/launch" "$R" || { echo "FAIL: $(check "$T/launch" "$R" 2>&1)"; exit 1; }
echo "ok: the guest started a thread, joined it (value 7), saw its write, a tpidrro of its own, and both threads registered"

echo "== the guest entry runs under the host's _pthread_start (lldb)"
lldb_check() { # entry-address-override: prints the verdict line
	perl -e 'alarm 60; exec @ARGV' -- "$T/launch" --root "$R" "$T/dyld" "$R/app/thr_probe" hold > "$D/hold.out" 2> "$D/hold.err" &
	local child=$!
	for _ in $(seq 1 100); do grep -q holding "$D/hold.out" && break; sleep 0.1; done
	grep -q holding "$D/hold.out" || { echo "no hold"; kill "$child" 2> /dev/null || true; return; }
	local e; e="${1:-$(sed -n 's/^entry //p' "$D/hold.out")}"
	THR_ENTRY="$e" lldb --batch -p "$child" -o "command script import $HERE/thr_lldb.py" -o detach > "$D/thr_lldb.out" 2> "$D/thr_lldb.err" || true
	wait "$child" 2> /dev/null || true
	grep -h "^THR_" "$D/thr_lldb.out" || echo "no verdict"
}
v="$(lldb_check)"; [ "$v" = THR_OK ] || { echo "FAIL: lldb verdict '$v'"; cat "$D/thr_lldb.out" "$D/thr_lldb.err"; exit 1; }
grep -q '_pthread_start' "$D/thr_lldb.out"
echo "ok: a thread's stack holds the guest entry above the host's _pthread_start (the host libpthread is a declared dependency of the guest runtime)"
v="$(lldb_check 1000)"; [ "$v" = THR_FAIL ] || { echo "FAIL: the lldb check passed with a wrong entry address ('$v')"; exit 1; }
echo "ok: control: the same check with a wrong entry address fails"

echo "== the thread table under eight simultaneous registrations (host unit test)"
tunit() { clang -arch arm64 -O1 -w "$HERE/thread_unit.c" "$1" -I"$LS" -o "$D/thread_unit" && limit "$D/thread_unit" > "$D/tunit.out" 2>&1; }
tunit "$LS/libsystem_thread.c" || { echo "FAIL: $(cat "$D/tunit.out")"; exit 1; }
echo "ok: 300 rounds of 8 threads registering together each find themselves ($(cat "$D/tunit.out"))"
sed 's/^static void tlock(void) .*/static void tlock(void) {}/' "$LS/libsystem_thread.c" > "$D/mut_thread_nolock.c"
cmp -s "$D/mut_thread_nolock.c" "$LS/libsystem_thread.c" && { echo "FAIL: mutation table_lock_noop changed nothing"; exit 1; }
if tunit "$D/mut_thread_nolock.c"; then echo "FAIL: mutation 'table_lock_noop' survived"; exit 1; fi
echo "ok: mutation 'table_lock_noop' is caught ($(head -c 60 "$D/tunit.out" | tr '\n' ' '))"

echo "== mutation probes"
MD="$REPO/src/startup/mldr"
CF=(-arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -I"$REPO/src/startup/mldr/macos" -I"$MD")
variant() { # name sed-expression: a launcher built from a changed copy of launch.c, in $D/NAME
	sed "$2" "$HERE/launch.c" > "$D/$1.c"
	cmp -s "$D/$1.c" "$HERE/launch.c" && { echo "FAIL: launcher variant $1 changed nothing"; exit 1; }
	clang "${CF[@]}" -I"$HERE" -c "$D/$1.c" -o "$D/$1.o"
	clang -arch arm64 -nostdlib -Wl,-e,_start "$T/macho_map.o" "$T/gmem.o" "$D/$1.o" -L"$(xcrun --show-sdk-path)/usr/lib" -lSystem -o "$D/$1"
	codesign -s - -f --entitlements "$T/ent.plist" "$D/$1" 2> /dev/null
}
variant mut_launch 's/int r = pthread_create(t, attr, host_start, c);/int r = 0; *t = (void *)1; host_start(c);/'
if check "$D/mut_launch" "$R" > "$D/mut1.log" 2>&1; then echo "FAIL: mutation 'inline_service' survived"; exit 1; fi
echo "ok: mutation 'inline_service' (the service runs the function on the calling thread) is caught ($(head -1 "$D/mut1.log" | cut -c1-100))"
variant noservice '/vec\[k++\] = put(&str, str_end, service_var);/d'
run "$D/noservice" "$R"
[ "$rc" = 1 ] && [ "$(cat "$D/ours.out")" = "spawn failed" ] || { echo "FAIL: without a thread service pthread_create must fail and the guest still run (rc=$rc $(cat "$D/ours.out") $(head -c 200 "$D/ours.err"))"; exit 1; }
echo "ok: a launcher without a thread service: libSystem still initialises and pthread_create fails (the in-launcher driver is such a launcher)"
mutate() { # name file sed-expression
	local name="$1" file="$2" expr="$3" M="$D/mut/$1"
	mkdir -p "$M/src" "$M/out" "$M/root/usr/lib" "$M/root/app"
	cp "$LS"/*.s "$LS"/*.c "$LS"/*.h "$LS"/*.tbd "$LS"/test_hooks.txt "$LS"/strip_dep.py "$LS"/tbd_symbols.py "$LS"/build.sh "$M/src/"
	cp -R "$LS/libc/." "$M/src/libc/"
	cp "$M/src/$file" "$M/src/$file.orig"
	sed -i '' -e "$expr" "$M/src/$file"
	cmp -s "$M/src/$file" "$M/src/$file.orig" && { echo "FAIL: mutation $name changed nothing"; exit 1; }
	"$M/src/build.sh" "$M/src" "$M/out"
	cp "$M/out/libSystem.B.dylib" "$M/root/usr/lib/"
	cp "$R/app/thr_probe" "$M/root/app/"
	if check "$T/launch" "$(cd "$M/root" && pwd -P)" > "$D/mut/$name.log" 2>&1; then echo "FAIL: mutation '$name' survived"; exit 1; fi
	echo "ok: mutation '$name' is caught ($(head -1 "$D/mut/$name.log" | cut -c1-100))"
}
mkdir -p "$D/mut"
mutate wrong_key libsystem_thread.c 's/table\[i\].key = k; table\[i\].host/table[i].key = k + 8; table[i].host/'
echo "threads PASS"

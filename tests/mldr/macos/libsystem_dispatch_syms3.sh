#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# -O2 guest test under dyld + launch (for live thread_service and main stack) covering batch 3
# of libdispatch-needed private libSystem symbols, plus parity and mutation probes.
. "$(dirname "$0")/mach_common.sh"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
PREBUILT_DYLD_DIR="${PREBUILT_DYLD_DIR:-${DYLD_OUT:-$REPO/build-macos/dyld/out}}"
TM="$OUT/libsystem/dsym3_rt"
R="$TM/root"
TMPFILE="$TM/dsyms3.tmp"
cleanup() {
	if [ -n "${OUT:-}" ]; then
		rm -rf "$OUT/libsystem"/msrc_dsym3_* "$OUT/libsystem"/mm_dsym3_* "$TMPFILE"
	fi
}
trap cleanup EXIT
mach_build

echo "== link-time facts & parity"
[ -z "$(nm -u "$MD/libSystem.B.dylib")" ] || { echo "FAIL: undefined symbols in libSystem.B.dylib"; exit 5; }
rb_lines="$(otool -l "$MD/libSystem.B.dylib" | grep -E 'rebase_size|bind_size')"
[ "$(printf '%s\n' "$rb_lines" | wc -l | tr -d ' ')" -eq 4 ] || { echo "FAIL: expected 4 rebase/bind size lines"; exit 5; }
printf '%s\n' "$rb_lines" | grep -qv ' 0$' && { echo "FAIL: non-zero rebase/bind size"; exit 5; }
tbd_cnt="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | wc -l | tr -d ' ')"
exp_cnt="$(nm -gU "$MD/libSystem.B.dylib" | wc -l | tr -d ' ')"
tbd_syms="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')"
exp_syms="$(nm -gU "$MD/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$tbd_cnt" = 406 ] && [ "$exp_cnt" = 406 ] && [ "$tbd_syms" = "$exp_syms" ] && [ "$tbd_syms" = "$LIBSYS_EXPORTS " ] || {
	echo "FAIL: tbd($tbd_cnt)/dylib($exp_cnt)/LIBSYS_EXPORTS mismatch"
	exit 5
}
echo "  ok: rebase_size=0 bind_size=0 nm_u=0 exports/tbd/LIBSYS_EXPORTS parity 406/406/406 OK"

mkdir -p "$TM" "$R/usr/lib" "$R/app"
if [ ! -x "$PREBUILT_DYLD_DIR/dyld" ]; then
	OUT="$PREBUILT_DYLD_DIR" env -u EXT "$DYLD_DIR/build.sh" > "$TM/dyld.build" 2>&1 || { tail -20 "$TM/dyld.build"; exit 2; }
fi
CF=(-arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$TM/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$TM/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$TM/launch.o"
clang -arch "$HOST_ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$TM/macho_map.o" "$TM/gmem.o" "$TM/launch.o" -o "$TM/launch"
codesign -s - -f "$TM/launch" 2> /dev/null
cp "$PREBUILT_DYLD_DIR/dyld" "$TM/dyld"
codesign -s - -f "$TM/dyld" 2> /dev/null

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_dispatch_syms3.c" -o "$R/app/dsyms3"
codesign -s - -f "$R/app/dsyms3" 2> /dev/null
R="$(cd "$R" && pwd -P)"

EXPECT=(
	pthread_sched_ok=1
	pthread_stackaddr_ok=1
	qos_max_par_ok=1
	workloop_destroy_ok=1
	guarded_open_close_ok=1
	guarded_kq_kevent_ok=1
)
dsyms3_ok() {
	rc=0
	rm -f "$TMPFILE"
	: > "$TM/dsyms3.why"
	rm -f "$R/usr/lib/libSystem.B.dylib" # a signed file overwritten in place can get the process killed
	cp "$1" "$R/usr/lib/libSystem.B.dylib" || return 1
	bound "$TM/launch" --root "$R" "$TM/dyld" "$R/app/dsyms3" "$TMPFILE" > "$TM/dsyms3.out" 2> "$TM/dsyms3.err" || rc=$?
	[ "$rc" != 137 ] || [ -n "${KILL_IS_VERDICT:-}" ] || { echo "FAIL: guest killed (rc 137), not a verdict"; exit 6; }
	[ "$rc" = 0 ] && want_all "$TM/dsyms3.out" "${EXPECT[@]}" > "$TM/dsyms3.why"
}

echo "== -O2 guest run (under dyld + launch)"
dsyms3_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$TM/dsyms3.why" 2>/dev/null) $(head -c 200 "$TM/dsyms3.err")"; cat "$TM/dsyms3.out" 2>/dev/null; exit 4; }
echo "  ok: ${#EXPECT[@]} checks passed"

echo "== mutation probes (each must be caught)"
probe_caught() {
	local key="$1"
	! dsyms3_ok "$MUT" || return 1
	{ grep -q "$key" "$TM/dsyms3.why" || [ "$rc" -ne 0 ]; } || return 1
	if [ "$rc" = 137 ]; then
		# a kill is a verdict only if the same dylib loads and runs another guest: that rules out a signature or loader kill
		local killed_rc="$rc"
		# the guest got through the four checks before the guarded one, so the kill comes from that call and not from the load
		want_all "$TM/dsyms3.out" pthread_sched_ok=1 pthread_stackaddr_ok=1 qos_max_par_ok=1 workloop_destroy_ok=1 > /dev/null || { echo "FAIL: the killed run did not finish the checks before the guarded one"; exit 6; }
		mach_run hello "$MUT"
		[ "$rc" = 0 ] && [ -s "$MD/hello.out" ] || { echo "FAIL: the dylib of the killed run does not run a plain guest (rc=$rc)"; exit 6; }
		rc="$killed_rc"
	fi
}

mach_mutate dsym3_gopen_stub libsystem.s 's/^STUBV guarded_open_np, 441, x4$/STUB guarded_open_np, 441/'
probe_caught 'guarded_open_close_ok' || { echo "FAIL: guarded_open_np STUBV->STUB mutation not caught"; exit 6; }
echo "  ok: guarded_open_np STUBV->STUB caught (rc=$rc)"

# close(2) on a guarded descriptor is a guard violation, which the kernel answers with SIGKILL: here the kill is the verdict, and the
# signature cannot be the cause because the dylib is copied to a new file for every run
mach_mutate dsym3_gclose_num libsystem.s 's/^STUB guarded_close_np, 442$/STUB guarded_close_np, 6/'
KILL_IS_VERDICT=1 probe_caught 'guarded_open_close_ok' || { echo "FAIL: guarded_close_np syscall nr mutation not caught"; exit 6; }
echo "  ok: guarded_close_np 442->6 caught (rc=$rc)"

mach_mutate dsym3_gkq_num libsystem.s 's/^STUB guarded_kqueue_np, 443$/STUB guarded_kqueue_np, 362/'
probe_caught 'guarded_kq_kevent_ok' || { echo "FAIL: guarded_kqueue_np syscall nr mutation not caught"; exit 6; }
echo "  ok: guarded_kqueue_np 443->362 caught (rc=$rc)"

mach_mutate dsym3_kevent_num libsystem.s 's/^STUB kevent_qos, 374$/STUB kevent_qos, 363/'
probe_caught 'guarded_kq_kevent_ok' || { echo "FAIL: kevent_qos syscall nr mutation not caught"; exit 6; }
echo "  ok: kevent_qos 374->363 caught (rc=$rc)"

mach_mutate dsym3_stack_low libsystem_thread.c 's/register_self((void \*)((u64)&stack_marker & ~15ul));/register_self((void *)((u64)\&stack_marker - (16ul << 20)));/'
probe_caught 'pthread_stackaddr_ok' || { echo "FAIL: pthread_get_stackaddr_np low-base mutation not caught"; exit 6; }
echo "  ok: pthread_get_stackaddr_np low base caught (rc=$rc)"

mach_mutate dsym3_wl_destroy libsystem_pthread.c 's/< 0 ? \*__error() : 0;/< 0 ? 0 : 0;/'
probe_caught 'workloop_destroy_ok' || { echo "FAIL: _pthread_workloop_destroy errno->0 mutation not caught"; exit 6; }
echo "  ok: _pthread_workloop_destroy errno->0 caught (rc=$rc)"

mach_mutate dsym3_sched_noop libsystem_pthread.c 's/a->sched_prio = param->sched_priority;/a->sched_prio = 0;/'
probe_caught 'pthread_sched_ok' || { echo "FAIL: pthread_attr_setschedparam no-op mutation not caught"; exit 6; }
echo "  ok: pthread_attr_setschedparam no-op caught (rc=$rc)"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_dispatch_syms3 OK"

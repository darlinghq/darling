#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Standalone -O2 guest test for libdispatch-needed private libSystem symbols, plus parity and mutation probes.
. "$(dirname "$0")/mach_common.sh"
cleanup() { if [ -n "${OUT:-}" ]; then rm -rf "$OUT/libsystem"/msrc_dsym_* "$OUT/libsystem"/mm_dsym_*; fi; }
trap cleanup EXIT
mach_build

echo "== link-time facts & parity"
[ -z "$(nm -u "$MD/libSystem.B.dylib")" ] || { echo "FAIL: undefined symbols in libSystem.B.dylib"; exit 5; }
otool -l "$MD/libSystem.B.dylib" | grep -E 'rebase_size|bind_size' | grep -qv ' 0$' && { echo "FAIL: non-zero rebase/bind size"; exit 5; }
tbd_syms="$(python3 -I "$LIBSYS_DIR/tbd_symbols.py" "$LIBSYS_DIR/libSystem.tbd" | LC_ALL=C sort | tr '\n' ' ')"
exp_syms="$(nm -gU "$MD/libSystem.B.dylib" | awk '{print $3}' | LC_ALL=C sort | tr '\n' ' ')"
[ "$tbd_syms" = "$exp_syms" ] && [ "$tbd_syms" = "$LIBSYS_EXPORTS " ] || { echo "FAIL: tbd/dylib/LIBSYS_EXPORTS mismatch"; exit 5; }
echo "  ok: rebase_size=0 bind_size=0 nm_u=0 exports/tbd/LIBSYS_EXPORTS parity OK"

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
	-Wl,-no_fixup_chains -Wl,-bind_at_load -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/libsystem_dispatch_syms.c" -o "$MD/dsyms"
codesign -s - -f "$MD/dsyms" 2> /dev/null

EXPECT=(
	vm_page_size_ok=1 ndr_ok=1
	ulock_wait_noerrno=1 ulock_wait_errno=1 ulock_wait_mismatch=1 ulock_wake_noerrno=1 ulock_wake_errno=1
	thread_switch_kr=0 madvise_ok=1 madvise_inval=1
	sigmask_block=1 sigmask_bad_how=1 sigsuspend_ok=1 sigmask_restore=1
	rand_ok=1 timebase_ok=1 mach_time_mono=1
	cgn_real_ok=1 cgn_mono_ok=1 cgn_inval_ok=1 sleep_ok=1 sleep_eintr_ok=1
	sem_create_kr=0 sem_wait_kr=0 sem_timedwait_to=31 sem_signal_kr=0 sem_timedwait_ok=0
	sem_destroy_kr=0 sem_signal_gone=f sem_create_null=4 sem_create_neg=4
)
dsyms_ok() {
	: > "$MD/dsyms.why"
	mach_run dsyms "$1"
	[ "$rc" = 0 ] && want_all "$MD/dsyms.out" "${EXPECT[@]}" > "$MD/dsyms.why"
}

echo "== -O2 guest run"
dsyms_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$MD/dsyms.why" 2>/dev/null) $(head -c 200 "$MD/dsyms.err")"; cat "$MD/dsyms.out" 2>/dev/null; exit 4; }
r1_a="$(grep '^rand_first=' "$MD/dsyms.out")"
dsyms_ok "$MD/libSystem.B.dylib" || { echo "FAIL: second run rc=$rc"; exit 4; }
r1_b="$(grep '^rand_first=' "$MD/dsyms.out")"
[ "$r1_a" = "$r1_b" ] || { echo "FAIL: rand not deterministic: $r1_a vs $r1_b"; exit 4; }
echo "  ok: ${#EXPECT[@]} checks + deterministic rand ($r1_a)"

echo "== mutation probes (each must be caught)"
mach_mutate dsym_pagesize libsystem_mach.c 's/unsigned long vm_page_size = 16384;/unsigned long vm_page_size = 4096;/'
! dsyms_ok "$MUT" && grep -q 'vm_page_size_ok' "$MD/dsyms.why" || { echo "FAIL: vm_page_size mutation not caught"; exit 6; }
echo "  ok: vm_page_size 16384->4096 caught"

mach_mutate dsym_ndr libsystem_mach.c 's/{ 0, 0, 0, 0, 1, 0, 0, 0 }/{ 0, 0, 0, 0, 0, 0, 0, 0 }/'
! dsyms_ok "$MUT" && grep -q 'ndr_ok' "$MD/dsyms.why" || { echo "FAIL: NDR_record mutation not caught"; exit 6; }
echo "  ok: NDR_record int_rep 1->0 caught"

mach_mutate dsym_sigmask libsystem.s '/^_pthread_sigmask:/,/^1:/ s/b.cs 1f/b.cs Lseterr/'
! dsyms_ok "$MUT" && grep -q 'sigmask_bad_how' "$MD/dsyms.why" || { echo "FAIL: pthread_sigmask mutation not caught"; exit 6; }
echo "  ok: pthread_sigmask b.cs 1f->Lseterr caught"

mach_mutate dsym_tb mach_trap.h 's/MACH_N_TIMEBASE_INFO = -89/MACH_N_TIMEBASE_INFO = -28/'
! dsyms_ok "$MUT" && grep -q 'timebase_ok' "$MD/dsyms.why" || { echo "FAIL: mach_timebase_info mutation not caught"; exit 6; }
echo "  ok: mach_timebase_info trap -89->-28 caught"

mach_mutate dsym_sem_disp libsystem_mach.c 's/MACH_DISP_MOVE_SEND << 16/MACH_DISP_COPY_SEND << 16/'
! dsyms_ok "$MUT" && grep -q 'sem_signal_gone' "$MD/dsyms.why" || { echo "FAIL: semaphore_destroy MOVE_SEND mutation not caught"; exit 6; }
echo "  ok: semaphore_destroy MOVE_SEND->COPY_SEND caught"

mach_mutate dsym_sleep libc/glue/glue.c 's/return elapsed >= seconds ? 0 : (unsigned int)(seconds - elapsed);/return 0;/'
! dsyms_ok "$MUT" && grep -q 'sleep_eintr_ok' "$MD/dsyms.why" || { echo "FAIL: sleep EINTR mutation not caught"; exit 6; }
echo "  ok: sleep EINTR remaining->0 caught"

mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_dispatch_syms OK"

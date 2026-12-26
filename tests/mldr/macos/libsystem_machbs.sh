#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Destination classification, special-port calls and the forked self-test in the private libSystem (arm64 macOS only). The kill
# probes end in SIGKILL (a crash report each) and run only with MACH_KILLS=1.
. "$(dirname "$0")/mach_common.sh"
mach_build
mach_guest m3 "$HERE/libsystem_machbs.c"
L3=(selftest_returned=1 special_kr=0 special_reply_id=db5 special_reply_complex=1 get_kr=0 get_nonzero=1 get_matches_raw=1 set_kr=0
	get_after_set_is_new=1 restore_kr=0 bootstrap_restored=1 bad_args_rc=fffffffffffffed0 bad_id_rc=fffffffffffffed1 sem_create_kr=0
	sem_nonzero=1 sem_msg_kr=0 sem_msg_rc=fffffffffffffed1 kobject_send_only_kr=4)
t3_ok() { mach_run m3 "$1"; [ "$rc" = 0 ] && want_all "$MD/m3.out" "${L3[@]}" > "$MD/m3.why"; }
echo "== T2b: classification, special ports, self-test"
t3_ok "$MD/libSystem.B.dylib" || { echo "FAIL: guest rc=$rc $(cat "$MD/m3.why" 2> /dev/null) $(head -c 300 "$MD/m3.err")"; exit 4; }
echo "  ok: ${#L3[@]} checks"
# observation behind the classifier: the host's own answer for a queue port and the task, thread, host names
echo "== the MIG id of mach_port_kobject agrees with the public API (probes/mach/e3_kobject_id.c)"
clang -arch "$HOST_ARCH" -Wno-deprecated-declarations -Wno-unused-function "$HERE/probes/mach/e3_kobject_id.c" -o "$MD/e3" || exit 2
bound "$MD/e3" 3230 3230 > "$MD/e3.out" 2>&1 || { echo "FAIL: e3 rc=$?"; exit 4; }
for w in queue=ffffffff task=2 thread=1 host=3; do
	grep -q "^id=3230 name=${w%%=*} .* rc=0 type=${w#*=}\$" "$MD/e3.out" || { echo "FAIL: MIG 3230 disagrees on ${w%%=*}"; cat "$MD/e3.out"; exit 4; }
	grep -q "^public ${w%%=*} kr=0 type=$(printf '%u' "0x${w#*=}")\$" "$MD/e3.out" || { echo "FAIL: public API disagrees on ${w%%=*}"; cat "$MD/e3.out"; exit 4; }
done
echo "  ok: id 3230 returns the public type for queue (~0), task (2), thread (1), host (3)"
echo "== self-test: a broken layout is loud (exit 70 naming the kernel build), the guest does not die silently"
# P1: a failing fork or wait4 must not make the self-test pass silently (the BSD calls report errors through the carry flag)
mach_mutate p1_fork libsystem_mach.c 's/pid = bsd(2, 0, 0, 0, 0, 0, &child, &err);/pid = bsd(6, -1, 0, 0, 0, 0, \&child, \&err);/'
mach_run m3 "$MUT" selftest
{ [ "$rc" = 70 ] && grep -q "could not fork" "$MD/m3.err"; } || { echo "FAIL: P1 failing fork: rc=$rc stderr=$(head -c 200 "$MD/m3.err")"; exit 6; }
echo "  ok: P1 a failing fork ends the guest with exit 70 and a message"
mach_mutate p1_wait libsystem_mach.c 's/bsd(7, pid, (long)&st, 0, 0, 0, 0, &werr)/bsd(6, -1, 0, 0, 0, 0, 0, \&werr)/'
mach_run m3 "$MUT" selftest
{ [ "$rc" = 70 ] && grep -q "could not wait" "$MD/m3.err"; } || { echo "FAIL: P1 failing wait4: rc=$rc stderr=$(head -c 200 "$MD/m3.err")"; exit 6; }
echo "  ok: P1 a failing wait4 ends the guest with exit 70 and a message"
# the OS build string as the system reports it
OSV="$(sysctl -n kern.osversion)"
if [ "${MACH_KILLS:-0}" = 1 ]; then
	mach_mutate selftest_break mach_msg.h 's/#define MACH_CLASS_QUEUE 0x400000000UL/#define MACH_CLASS_QUEUE 0UL/'
	mach_run m3 "$MUT" selftest
	{ [ "$rc" = 70 ] && grep -q "kern.osversion=$OSV\$" "$MD/m3.err"; } || { echo "FAIL: broken layout: rc=$rc stderr=$(head -c 300 "$MD/m3.err")"; exit 6; }
	echo "  ok: broken queue class: rc 70, stderr names kern.osversion=$OSV"
	echo "== deletion probe: no classification (every send gets the queue class)"
	mach_mutate noclassify libsystem_mach.c 's/if (option \& MACH_OPT_SEND) cls = dest_class(((mach_hdr_t \*)msg)->remote);/;/'
	mach_run m3 "$MUT"
	[ "$rc" = 137 ] || { echo "FAIL: without classification the task-port send must be SIGKILLed: rc=$rc"; exit 6; }
	echo "  ok: task-port send without classification: rc 137"
	echo "== mutation probes"
	mach_mutate onlytask libsystem_mach.c 's/return m.body\[3\] == KOBJECT_NONE ? MACH_CLASS_QUEUE : MACH_CLASS_KOBJECT;/return m.body[3] >= 1 \&\& m.body[3] <= 3 ? MACH_CLASS_KOBJECT : MACH_CLASS_QUEUE;/'
	mach_run m3 "$MUT"
	[ "$rc" = 137 ] || { echo "FAIL: only types 1-3 as kernel objects: the semaphore send must be SIGKILLed, rc=$rc"; exit 6; }
	echo "  ok: treating only types 1, 2, 3 as kernel objects kills the semaphore send (rc 137)"
	mach_mutate swapclass libsystem_mach.c 's/return m.body\[3\] == KOBJECT_NONE ? MACH_CLASS_QUEUE : MACH_CLASS_KOBJECT;/return m.body[3] == KOBJECT_NONE ? MACH_CLASS_KOBJECT : MACH_CLASS_QUEUE;/'
	mach_run m3 "$MUT"
	[ "$rc" = 70 ] || { echo "FAIL: swapped classes: the self-test must catch it (rc 70), rc=$rc"; exit 6; }
	echo "  ok: swapped queue and kernel-object classes: caught by the self-test (rc 70) before the task-port send"
else echo "  skipped: kill probes (MACH_KILLS=1)"; fi
mach_mutate badid libsystem_mach.c 's/MIG_TASK_GET_SPECIAL = 3409/MIG_TASK_GET_SPECIAL = 3499/'
! t3_ok "$MUT" || { echo "FAIL: wrong MIG id not caught"; exit 6; }
echo "  ok: wrong task_get_special_port id fails the special-port checks"
mach_no_strays
[ "$fail" = 0 ] && echo "libsystem_machbs OK"

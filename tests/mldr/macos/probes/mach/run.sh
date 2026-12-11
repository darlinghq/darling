#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# raw Mach traps (arm64, macOS 26.1 only; libSystem still initialises in these processes). Side effects:
# 4 deliberate kills (crash reports in ~/Library/Logs/DiagnosticReports), task_for_pid(1) denied.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/mach}"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
mkdir -p "$OUT"
raw() { # a guest that makes no libSystem calls: entry is main, raw svc only
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
		-lSystem "$HERE/$1.c" -o "$OUT/$1" && codesign -s - -f "$OUT/$1" 2> /dev/null
}
raw e1_traps
T() { perl -e 'alarm 30; exec @ARGV' "$@"; } # every run is bounded: a mutated trap may hang
run() { local o="$1"; shift; T "$@" > "$o" || check "$* exited $? (142 = hung, killed by the alarm)"; }
fail=0
check() { echo "FAIL: $*"; fail=1; }
want() { grep -qx "$2" "$1" || check "$1 lacks: $2"; }
wantkv() { want "$1" "${2%%=*}=0x$(printf '%016x' "0x${2#*=}")"; }
killed() { local rc=0; T "$OUT/e1_traps" "$1" > "$OUT/e1k.out" 2>&1 || rc=$?; { [ "$rc" = "$2" ] && ! grep -q survived "$OUT/e1k.out"; } || check "mode $1: rc=$rc, want $2"; }

run "$OUT/e1.out" "$OUT/e1_traps"
for l in task_self_stable=1 names_distinct=1 reply_port_is_receive_right=1 thread_self_is_not_receive=1 host_info_on_host_rc=0 \
	host_info_on_thread_rc=4 mig_reply_id_is_request_plus_100=1 mig_bad_args_rc=fffffffffffffed0 mig_bad_id_rc=fffffffffffffed1 \
	insert_right_kr=0 send_kr=0 recv_kr=0 recv_id=1092 recv_payload=feedbeef old_trap_rcv_timeout_kr=10004003 dealloc_kr=0 \
	dealloc_again_kr=11 mod_refs_drop_kr=0 mod_refs_again_fails=1 swtch_pri_ok=1 thread_switch_kr=0 port_construct_kr=0 \
	port_destruct_kr=0 vm_allocate_kr=0 vm_allocate_aligned=1 vm_dealloc_kr=0 sem_create_kr=0 sem_create_rc=0 \
	sem_create_name_nonzero=1 sem_signal_kr=0 sem_wait_kr=0 sem_bad_name_kr=f mk_timer_create_nonzero=1 mk_timer_arm_kr=0 \
	mk_timer_fire_kr=0 mk_timer_destroy_kr=0 pid_for_task_kr=0 pid_matches_getpid=1 task_for_pid_self_kr=0 task_for_pid_1_kr=5; do
	wantkv "$OUT/e1.out" "$l"
done
killed s 137 # legacy mach_msg_trap send: SIGKILL by guard
killed k 137 # send-only to a kernel object
killed v 137 # vector form with our arguments
killed b 140 # unknown trap number: SIGSYS

if [ "$fail" = 0 ]; then echo "ALL PASS (macOS 26.1 arm64 only; raw traps proven inside an initialised libSystem process)"; else echo "SOME FAILED"; exit 1; fi

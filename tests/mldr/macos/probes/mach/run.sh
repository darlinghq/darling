#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# raw Mach traps + bootstrap (arm64, macOS 26.1 only; libSystem still initialises in these processes). Side effects:
# 5 deliberate kills (crash reports in ~/Library/Logs/DiagnosticReports), task_for_pid(1) denied; RUN_SEND=1 adds a junk send.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/mach}"
. "$HERE/../../../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "the probes run arm64 Mach code"
mkdir -p "$OUT"
raw() { # a guest that makes no libSystem calls: entry is main, raw svc only
	clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main \
		-lSystem "$HERE/$1.c" -o "$OUT/$1" && codesign -s - -f "$OUT/$1" 2> /dev/null
}
host() { clang -arch "$HOST_ARCH" -Wall -Werror -Wno-deprecated-declarations "$HERE/$1.c" -o "$OUT/$1"; }
raw e1_traps; raw e2_bootstrap; raw e2_hostile; host e2_subset; host e2_hostclient; host capture; host e4_regcap; host e5_sender; host e5_client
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

# against the real launchd (no names are registered, nothing is sent unless RUN_SEND=1)
SEND_ARGS=(); [ "${RUN_SEND:-0}" = 1 ] && SEND_ARGS=(com.apple.system.notification_center x send)
run "$OUT/e2.out" "$OUT/e2_bootstrap" "${SEND_ARGS[@]+"${SEND_ARGS[@]}"}"
for l in bootstrap_port_nonzero=1 lookup_kr=0 lookup_error=0 service_port_nonzero=1 lookup_missing_kr=0 lookup_missing_error=44e \
	set_bootstrap_kr=0 bootstrap_is_new_port=1 restore_kr=0 bootstrap_restored=1; do wantkv "$OUT/e2.out" "$l"; done
[ "${RUN_SEND:-0}" = 1 ] && wantkv "$OUT/e2.out" send_to_service_kr=0
run "$OUT/e2n.out" "$OUT/e2_bootstrap" darling.test.echo   # not a host service: unknown (0x44e)
wantkv "$OUT/e2n.out" lookup_error=44e; wantkv "$OUT/e2n.out" service_port_nonzero=0
# key ablation of the lookup dict: which keys launchd needs (bit i drops key i; 128 corrupts the name tag)
for m in 2 4 32 64; do run "$OUT/ab.out" "$OUT/e2_bootstrap" com.apple.system.notification_center $m; wantkv "$OUT/ab.out" ablate_service_port_nonzero=1; done
for m in 1 8 16 128; do run "$OUT/ab.out" "$OUT/e2_bootstrap" com.apple.system.notification_center $m; wantkv "$OUT/ab.out" ablate_service_port_nonzero=0; done
run "$OUT/subset.out" "$OUT/e2_subset"; want "$OUT/subset.out" "bootstrap_subset_kr=17"

# E4: the register and check_in requests a public-API client sends, observed on a port we serve (nothing reaches the real launchd).
# Each live request must have the facts of its fixture (id, descriptor count, key:tag list, type value), and differ from the lookup's.
facts() { T "$OUT/capture" "$OUT/e4_regcap" "$1" darling.test.reg 2>&1 | grep -v '^kr=' | perl "$HERE/hexfacts.pl"; }
fixfacts() { perl "$HERE/hexfacts.pl" < "$HERE/fixtures/$1.hex"; }
idof() { echo "${1%% *}"; }
for c in register check_in look_up; do [ "$(facts $c)" = "$(fixfacts $c)" ] || check "E4 $c: request differs from fixtures/$c.hex: $(facts $c)"; done
for c in register check_in; do [ "$(idof "$(fixfacts $c)")" != "$(idof "$(fixfacts look_up)")" ] || check "E4 $c: id equals the lookup's"; done
case "$(facts register)" in *" descs=2 domdesc=1 "*) ;; *) check "E4: register's domain port is not descriptor 1";; esac # so its service port is descriptor 0
[ "$(fixfacts register | sed 's/.* type=//')" = "$(fixfacts look_up | sed 's/.* type=//')" ] || check "E4: type values differ between register and lookup"

# behind our bootstrap port, served by the test-only echo_service (machsrv with one private service): error reply, fork child, host client.
# Proxy, wrong tag and hostile requests are covered by tests/mldr/macos/machsrv_run.sh.
MS="$REPO/src/startup/mldr/macos/machsrv"
clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$MS" "$MS/test/echo_service.c" "$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c" -o "$OUT/echo_service"
runl() { local o="$1"; shift; T "$@" > "$o" 2> "${o%.out}.log" || check "$* exited $? (142 = hung, killed by the alarm)"; } # stdout the guest's, stderr the server log
runl "$OUT/ms.out" "$OUT/echo_service" "$OUT/e2_bootstrap" darling.test.echo fork send
want "$OUT/ms.log" "lookup status=0 name=darling.test.echo"; want "$OUT/ms.log" "lookup status=0 name=com.example.no-such-service"
wantkv "$OUT/ms.out" lookup_missing_error=44e; wantkv "$OUT/ms.out" service_port_nonzero=1; wantkv "$OUT/ms.out" send_to_service_kr=0
want "$OUT/ms.log" "child_exit=0"; wantkv "$OUT/ms.out" fork_child_lookup_kr=0; wantkv "$OUT/ms.out" fork_child_exit_status=0
[ "$(grep -cx 'lookup status=0 name=darling.test.echo' "$OUT/ms.log")" = 2 ] || check "fork child lookup did not reach the server"
runl "$OUT/ms4.out" "$OUT/echo_service" "$OUT/e2_hostclient" darling.test.echo # host libxpc client: rejects our replies (see E5)
want "$OUT/ms4.out" "darling.test.echo kr=22"; want "$OUT/ms4.log" "lookup status=0 name=darling.test.echo"
# E5: launchd's own answers (one with a port, one error 1102) are accepted when launchd sends them to the client and refused (22)
# when we send the same body on. Bootstrap port, destination and sender differ together between the two. launchd cannot answer that
# client for us: passing on the client's reply right is an EXC_GUARD kill of the mover.
E5=(com.apple.system.notification_center com.example.no-such-service)
run "$OUT/e5h.out" "$OUT/e2_hostclient" "${E5[@]}"
want "$OUT/e5h.out" "${E5[0]} kr=0"; want "$OUT/e5h.out" "${E5[1]} kr=1102"
relayed() { # LOG DOMAIN: both look-ups reached us with DOMAIN's port as domain port, launchd answered them, we sent both answers on
	for p in 0 1; do want "$1" "launchd_reply pid=1 euid=0 port=$p"; done
	for l in "request domain=$2" 'relay kr=0' 'req_pid=.*'; do [ "$(grep -cx "$l" "$1")" = 2 ] || check "$1: want two lines: $l"; done
}
for m in relay relay-pid; do
	runl "$OUT/e5-$m.out" "$OUT/e5_sender" "$m" "$OUT/e2_hostclient" "${E5[@]}"
	for n in "${E5[@]}"; do want "$OUT/e5-$m.out" "$n kr=22"; done
	relayed "$OUT/e5-$m.log" ours
done
want "$OUT/e5-relay.log" "req_pid=server"; want "$OUT/e5-relay-pid.log" "req_pid=client"
# the port passed to bootstrap_look_up goes out as the domain port; the request goes to the task's bootstrap port either way
runl "$OUT/e5-named.out" "$OUT/e5_sender" named "$OUT/e5_client" named "${E5[@]}" # names our port: nothing reaches us
for n in "${E5[@]}"; do want "$OUT/e5-named.out" "$n kr=112"; done
[ ! -s "$OUT/e5-named.log" ] || check "E5 named: a message reached our port"
runl "$OUT/e5-given.out" "$OUT/e5_sender" given "$OUT/e5_client" given "${E5[@]}" # our bootstrap port, names launchd's
for n in "${E5[@]}"; do want "$OUT/e5-given.out" "$n kr=22"; done
relayed "$OUT/e5-given.log" launchd
# positive control: a client that does not check, our raw guest, gets launchd's port and error through the same relay
runl "$OUT/e5-raw0.out" "$OUT/e5_sender" relay "$OUT/e2_bootstrap" "${E5[0]}" 0
wantkv "$OUT/e5-raw0.out" ablate_service_port_nonzero=1; wantkv "$OUT/e5-raw0.out" ablate_lookup_error=0
runl "$OUT/e5-raw1.out" "$OUT/e5_sender" relay "$OUT/e2_bootstrap" "${E5[1]}" 0
wantkv "$OUT/e5-raw1.out" ablate_service_port_nonzero=0; wantkv "$OUT/e5-raw1.out" ablate_lookup_error=44e
rc=0; T "$OUT/e5_sender" direct "$OUT/e2_hostclient" "${E5[0]}" > "$OUT/e5-direct.out" 2>&1 || rc=$?
[ "$rc" = 137 ] || check "E5 direct: rc=$rc, want 137 (moving a reply right is a guard kill)"
want "$OUT/e5-direct.out" "request domain=ours" # it was serving when it was killed
! grep -q 'forward kr' "$OUT/e5-direct.out" || check "E5 direct: the send returned"
if [ "$fail" = 0 ]; then echo "ALL PASS (macOS 26.1 arm64 only; raw traps proven inside an initialised libSystem process)"; else echo "SOME FAILED"; exit 1; fi

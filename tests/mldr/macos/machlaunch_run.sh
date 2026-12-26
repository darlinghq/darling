#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv as the guest's parent: lookups, lifetime (guest killed, machsrv killed, SIGTERM) and a scan of the guest's rights.
# Every run is bounded and every process we start is waited on or killed. MACH_KILLS=1 adds the one send that SIGKILLs the guest.
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"; MO="$OUT/machsrv"; mkdir -p "$MO"
mach_build
build_ms() { "$1/build.sh" "$1" "$2" > "$2.build" 2>&1; } # SRC OUT
build_ms "$MS" "$MO/real" || { echo "FAIL: machsrv build"; cat "$MO/real.build"; exit 2; }
MACHSRV="$MO/real/machsrv"; ALLOW="$MS/allowlist.txt"; DYLIB="$MD/libSystem.B.dylib"
mach_guest m6 "$HERE/machlaunch_guest.c"
mach_guest m7 "$HERE/rights_scan.c"
PIDS=""
cleanup() { for p in $PIDS; do kill -9 "$p" 2> /dev/null || true; done; }
trap cleanup EXIT
alive() { kill -0 "$1" 2> /dev/null; }
wait_gone() { local i; for i in $(seq 1 "$2"); do alive "$1" || return 0; sleep 0.5; done; return 1; } # PID HALF_SECONDS
wait_line() { local i; for i in $(seq 1 100); do grep -q "$2" "$1" 2> /dev/null && return 0; sleep 0.1; done; return 1; } # FILE PATTERN

# run_machsrv BIN NAME GUEST [ARG]: machsrv in the foreground, bounded; its status in $rc, guest stdout in $MO/NAME.out
run_machsrv() { local bin="$1" n="$2"; shift 2; rc=0; bound "$bin" --allowlist "$ALLOW" --run "$MD/launcher" "$@" > "$MO/$n.out" 2> "$MO/$n.err" || rc=$?; }
lookup_ok() { # BIN: allowed name proxied, denied name refused, machsrv exits with the guest's status 7
	run_machsrv "$1" lk "$MD/m6" "$DYLIB" lookup
	[ "$rc" = 7 ] && want_all "$MO/lk.out" lookup_allowed_kr=0 allowed_port_nonzero=1 lookup_denied_kr=44e denied_port_nonzero=0 > "$MO/lk.why"
}
echo "== T6b: guest behind machsrv --run"
lookup_ok "$MACHSRV" || { echo "FAIL: rc=$rc $(cat "$MO/lk.why" 2> /dev/null) $(head -c 400 "$MO/lk.err")"; exit 4; }
echo "  ok: allowed host name proxied, denied name 1102, machsrv exited with the guest's status 7"

lifetime_guest_killed() { # BIN: kill -9 the guest; machsrv must reap it and exit with 128+9 within 10 s
	rm -f "$MO/lt.out"
	"$1" --allowlist "$ALLOW" --run "$MD/launcher" "$MD/m6" "$DYLIB" sleep > "$MO/lt.out" 2> "$MO/lt.err" & local ms=$!
	PIDS="$PIDS $ms"
	wait_line "$MO/lt.out" "^pid=0x" || { kill -9 $ms 2> /dev/null; return 1; }
	local gp; gp=$(printf '%d' "0x$(sed -n 's/^pid=0x0*\(.*\)$/\1/p' "$MO/lt.out" | head -1)")
	kill -9 "$gp" 2> /dev/null || { kill -9 $ms 2> /dev/null; return 1; }
	if wait_gone $ms 20; then wait $ms || lt_rc=$?; else kill -9 $ms 2> /dev/null; wait $ms 2> /dev/null || true; return 1; fi
	[ "${lt_rc:-0}" = 137 ] && ! alive "$gp"
}
echo "== lifetime: guest killed"
lt_rc=0; lifetime_guest_killed "$MACHSRV" || { echo "FAIL: machsrv did not reap the killed guest and exit 137 (rc=${lt_rc:-?})"; exit 4; }
echo "  ok: guest SIGKILLed, machsrv exited 137 and neither is left (kill -0)"

echo "== lifetime: machsrv killed, the guest's next lookup errors instead of hanging"
"$MACHSRV" --allowlist "$ALLOW" --run "$MD/launcher" "$MD/m6" "$DYLIB" sleep > "$MO/mk.out" 2> "$MO/mk.err" & ms=$!
PIDS="$PIDS $ms"
wait_line "$MO/mk.out" "^pid=0x" || { echo "FAIL: guest did not start"; exit 4; }
gp=$(printf '%d' "0x$(sed -n 's/^pid=0x0*\(.*\)$/\1/p' "$MO/mk.out" | head -1)")
PIDS="$PIDS $gp"
kill -9 $ms; wait $ms 2> /dev/null || true
wait_gone "$gp" 40 || { echo "FAIL: the orphaned guest is still running after 20 s (a hang)"; exit 4; }
want_all "$MO/mk.out" allowed_port_nonzero=0 > /dev/null && ! grep -qx "lookup_allowed_kr=0x0000000000000000" "$MO/mk.out" || { echo "FAIL: lookup after machsrv died: $(tr '\n' ' ' < "$MO/mk.out")"; exit 4; }
echo "  ok: $(grep lookup_allowed_kr "$MO/mk.out")"

sigterm_forwarded() { # BIN: SIGTERM to machsrv must reach the guest; machsrv exits with 128+15
	"$1" --allowlist "$ALLOW" --run "$MD/launcher" "$MD/m6" "$DYLIB" sleep > "$MO/st.out" 2> "$MO/st.err" & local ms=$! st_rc=0
	PIDS="$PIDS $ms"
	wait_line "$MO/st.out" "^pid=0x" || { kill -9 $ms 2> /dev/null; return 1; }
	local gp; gp=$(printf '%d' "0x$(sed -n 's/^pid=0x0*\(.*\)$/\1/p' "$MO/st.out" | head -1)")
	kill -TERM $ms
	if wait_gone $ms 20; then wait $ms || st_rc=$?; else kill -9 $ms $gp 2> /dev/null; wait $ms 2> /dev/null || true; return 1; fi
	[ "$st_rc" = 143 ] && ! alive "$gp"
}
echo "== SIGTERM is forwarded to the guest"
sigterm_forwarded "$MACHSRV" || { echo "FAIL: SIGTERM did not end the guest and machsrv with 143"; exit 4; }
echo "  ok: SIGTERM to machsrv: the guest ended, machsrv exited 143"

echo "== the proxied port enforces its reply-port kind (observed): a strict reply port works"
run_machsrv "$MACHSRV" rp "$MD/m6" "$DYLIB" reply
{ [ "$rc" = 0 ] && want_all "$MO/rp.out" send_kr=0 > /dev/null; } || { echo "FAIL: send with a strict reply port: rc=$rc $(tr '\n' ' ' < "$MO/rp.out")"; exit 4; }
echo "  ok: a message with an MPO_REPLY_PORT reply port reaches the proxied service (kr 0)"
if [ "${MACH_KILLS:-0}" = 1 ]; then
	run_machsrv "$MACHSRV" pl "$MD/m6" "$DYLIB" plain
	[ "$rc" = 137 ] || { echo "FAIL: a plain reply port sent to the proxied port must be SIGKILLed: rc=$rc"; exit 4; }
	echo "  ok: the same message with a plain receive port as reply port: guest SIGKILLed (rc 137)"
else echo "  skipped: plain-reply send that SIGKILLs the guest (MACH_KILLS=1)"; fi

echo "== rights scan: what the guest's IPC space holds"
run_machsrv "$MACHSRV" sc "$MD/m7" "$DYLIB"
scan_ok() { # FILE: exactly the expected send rights and no path to the real launchd
	local f="$1" bs
	bs=$(sed -n 's/^bootstrap=//p' "$f")
	[ "$(grep -c '^right ' "$f")" -gt 0 ] || { echo "no rights listed"; return 1; }
	# send-only rights to message queues: exactly one, and it is the bootstrap port
	[ "$(grep '^right ' "$f" | grep -c 'type=0x00010000 kobject=0xffffffff')" = 1 ] || { echo "want exactly one send-only queue right"; return 1; }
	grep -q "^right name=$bs type=0x00010000 kobject=0xffffffff" "$f" || { echo "the one queue right is not the bootstrap port"; return 1; }
	# the kernel objects behind send rights: thread (1), task (2), and the two others of the library
	[ "$(grep '^right ' "$f" | grep 'type=0x00010000' | grep -vc 'kobject=0xffffffff')" = 4 ] || { echo "want four kernel-object send rights"; return 1; }
	[ "$(grep '^right ' "$f" | grep -c 'type=0x0003')" = 1 ] || { echo "want one local send+receive"; return 1; }
	# no right may answer the denied name with a port
	! grep -q 'denied_port=0x[0-9a-f]*[1-9a-f]' "$f" || { echo "a right answered the denied name with a port"; return 1; }
	grep -q "denied_kr=0x0000044e" "$f" || { echo "the bootstrap port did not refuse the denied name"; return 1; }
	return 0
}
[ "$rc" = 0 ] && scan_ok "$MO/sc.out" > "$MO/sc.why" || { echo "FAIL: scan rc=$rc: $(cat "$MO/sc.why" 2> /dev/null)"; cat "$MO/sc.out"; exit 4; }
echo "  ok: $(grep -c '^right ' "$MO/sc.out") rights; the only send right to a message queue is machsrv's bootstrap port, no right reaches the real launchd"

echo "== deletion and mutation probes (each must be caught)"
# plain spawn, no special port: the guest keeps the real bootstrap port
rc=0; bound "$MD/launcher" "$MD/m6" "$DYLIB" lookup > "$MO/plain.out" 2> /dev/null || rc=$?
! want_all "$MO/plain.out" lookup_denied_kr=44e denied_port_nonzero=0 > /dev/null || { echo "FAIL: the lookup test passed with the real bootstrap port"; exit 6; }
echo "  ok: plain spawn without machsrv: the denied name is answered by the real launchd, the lookup test fails"
rc=0; bound "$MD/launcher" "$MD/m7" "$DYLIB" > "$MO/plainscan.out" 2> /dev/null || rc=$?
[ "$rc" = 0 ] || { echo "FAIL: the plain scan must end by itself, not by a kill: rc=$rc"; exit 6; }
! scan_ok "$MO/plainscan.out" > /dev/null 2>&1 || { echo "FAIL: the scan passed with the real bootstrap port"; exit 6; }
echo "  ok: the scan fails when the guest holds the real bootstrap port"
# no waitpid: machsrv never learns that the guest is gone
src="$OUT/machsrv/msrc_nowait"; rm -rf "$src"; cp -R "$MS" "$src"
sed -i '' 's/pid_t w = waitpid(pid, status, WNOHANG);/pid_t w = 0; (void)status;/' "$src/machsrv.c"
cmp -s "$MS/machsrv.c" "$src/machsrv.c" && { echo "FAIL: probe changed nothing"; exit 6; }
build_ms "$src" "$MO/nowait" || { echo "FAIL: probe did not build"; exit 6; }
lt_rc=0; ! lifetime_guest_killed "$MO/nowait/machsrv" || { echo "FAIL: lifetime test passed without waitpid"; exit 6; }
echo "  ok: without waitpid machsrv does not exit when the guest is killed"
# no forwarding: the guest never sees the signal
src2="$OUT/machsrv/msrc_nofwd"; rm -rf "$src2"; cp -R "$MS" "$src2"
sed -i '' 's/if (child > 0) kill(child, sig);/(void)sig;/' "$src2/machsrv_main.c"
cmp -s "$MS/machsrv_main.c" "$src2/machsrv_main.c" && { echo "FAIL: probe changed nothing"; exit 6; }
build_ms "$src2" "$MO/nofwd" || { echo "FAIL: probe did not build"; exit 6; }
! sigterm_forwarded "$MO/nofwd/machsrv" || { echo "FAIL: SIGTERM test passed without forwarding"; exit 6; }
echo "  ok: without forwarding the guest outlives SIGTERM to machsrv"
PIDS=""
trap - EXIT; cleanup
mach_no_strays
ps -axo command= | grep -F "$MO/" | grep -v grep && { echo "FAIL: machsrv left behind"; exit 3; }
[ "$fail" = 0 ] && echo "machlaunch_run OK"

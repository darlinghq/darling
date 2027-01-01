#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The window calls of the client library (client/dh_client_window.c), host side: tests/window/win_client.c against a dh-provider process that
# has the window kind, and the native guest library build. One section per mode of win_client, each with its mutations.
# Usage: client.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [api|present|events|thread|lock|two|overflow|kill|killwait|killlock|multi|fake|reap|foreign|fork|shipped|guest|plant]...
# One line per case (ok, or FAIL name), then one line per mutation (caught, or NOT CAUGHT). Exit 1 if a case failed, a case count differs from the
# expected one, or a mutation was not caught. A mutation is caught only if the test exits 1 and prints "FAIL <case>": a signal is a harness error.
# The provider is built here from copies: the window kind is added to kinds[] (the shipped dh_channel.c is not changed). Section shipped runs the api
# cases against the provider as tools/build_host.sh makes it: a window kind that is missing there ends the connection.
set -uo pipefail
D="$(cd "$(dirname "$0")/../.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"; MS="$MLDR/machsrv"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MUTS=1; SECTIONS=()
usage() { echo "usage: client.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [api|present|events|thread|lock|two|overflow|kill|killwait|killlock|multi|fake|reap|foreign|fork|shipped|guest|plant]..." >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--san) shift; case "${1:-}" in address | thread | undefined) SAN=(-fsanitize="$1") ;; *) usage ;; esac ;;
	--no-mut) MUTS=0 ;;
	api | present | events | thread | lock | two | overflow | kill | killwait | killlock | multi | fake | reap | foreign | fork | shipped | guest | plant) SECTIONS+=("$1") ;;
	*) usage ;;
	esac
	shift
done
[ ${#SECTIONS[@]} -gt 0 ] || { SECTIONS=(api present events thread lock two overflow kill killwait killlock multi fake reap shipped guest); [ ${#SAN[@]} -eq 0 ] || SECTIONS+=(plant); }
RUN="$(mktemp -d "${TMPDIR:-/tmp}/dh-client-$ARCH.XXXXXX")" || exit 2
trap '[ -n "${DH_KEEP:-}" ] || rm -rf "$RUN"' EXIT
SRC="$RUN/src"; mkdir "$SRC" || exit 2
cp "$D"/include/*.h "$D"/provider/*.[hc] "$D"/provider/window/*.[hc] "$D"/client/*.[hc] "$D/tests/window/win_client.c" "$D/tests/dh_test_spawn.h" "$SRC/"
cp "$SRC/dh_channel.c" "$RUN/dh_channel.orig" # core() patches a copy of this, in every build directory
cp "$MS"/{machsrv.c,machsrv.h,xpc_lookup.c,xpc_lookup.h,xpc_dict.c,xpc_dict.h,proxy.c} "$SRC/"
MUT="$D/../macos-bridge/mutate.py"
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0
bad=0; n=0; nm=0
# The provider is built with the sanitizer too, except TSan: a TSan provider dies (SIGSEGV in __tsan::MetaMap::AllocBlock, 17 in 84 runs of api, 0 in 60 without
# TSan) when malloc reuses the address of a region that dh_region.c unmapped with mach_vm_deallocate, which TSan does not see. So with --san thread only the
# client is built with TSan; the provider's own threads are covered by window.sh under TSan.
PSAN=(); [ "${SAN[*]:-}" = "-fsanitize=thread" ] || PSAN=(${SAN[@]+"${SAN[@]}"})
CF=(-arch "$ARCH" -g -O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-gnu-statement-expression)
# UBSan must end the program at its first report: it does not by itself, and a report in a log nobody reads is no report
[ "${SAN[*]:-}" != "-fsanitize=undefined" ] || CF+=(-fno-sanitize-recover=undefined)
core() { # the provider's core, in dir $1: the window kind in kinds[]; and, while the window provider (W6b) still has its own copies of audio's calls, a copy of dh_window.c that uses the real ones
	python3 -I - "$1" << 'PYEND'
import sys
d = sys.argv[1]
def patch(name, pairs):
    s = open(d + "/" + name).read()
    for a, b in pairs:
        if s.count(a) != 1: sys.exit("core patch: %r occurs %d times in %s" % (a, s.count(a), name))
        s = s.replace(a, b)
    open(d + "/" + name, "w").write(s)
patch("dh_channel.c", [('#include "dh_channel_core.h"\n', '#include "dh_channel_core.h"\n#include "dh_window.h"\n'), ('#endif\n\tNULL\n};', '#endif\n\t&dh_window_ops,\n\tNULL\n};')])
if "void dh_chan_disconnect(dh_chan *ch, const char *why);" in open(d + "/dh_window.c").read(): # the core has the real ones now, with a status as the reason
    patch("dh_window.c", [("uint32_t dh_chan_handle(const dh_chan *ch);\nvoid dh_chan_disconnect(dh_chan *ch, const char *why);\n", ""), ("dh_chan_disconnect(w->ch, why);", "dh_chan_disconnect(w->ch, DH_E_LIMIT);")])
PYEND
}
build() { # dir: the provider and the test, from the sources in dir
	local d=$1
	cp "$RUN/dh_channel.orig" "$d/dh_channel.c"
	core "$d" || return 1
	clang "${CF[@]}" ${PSAN[@]+"${PSAN[@]}"} -I"$d" "$d/dh_provider.c" "$d/dh_bootstrap_raw.c" "$d/dh_window.c" "$d/dh_region.c" -o "$d/dh-provider" > "$d/build.log" 2>&1 || return 1
	# dh_client_chan.c without DH_HOST_SIDE: the test needs dh_doorbell_port, which the host build refuses (the library's native guest build has it)
	clang "${CF[@]}" ${SAN[@]+"${SAN[@]}"} -I"$d" -c "$d/dh_client_chan.c" -o "$d/chan_native.o" >> "$d/build.log" 2>&1 || return 1
	clang "${CF[@]}" ${SAN[@]+"${SAN[@]}"} -DDH_HOST_SIDE -DDH_TEST_QLOCK -I"$d" "$d/win_client.c" "$d"/dh_client{,_region,_window}.c "$d/dh_bootstrap_raw.c" "$d/chan_native.o" \
		"$d"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -lpthread -o "$d/win_client" >> "$d/build.log" 2>&1 || return 1
	codesign -s - -f "$d/dh-provider" "$d/win_client" > /dev/null 2>&1
}
# The test runs in its own process group with the slot's descriptor 9 closed, and a watcher (which has outlived nothing but the test) ends the whole group when the test
# is gone, by the alarm, by KILL or by anything else: the provider it spawned is in the group, so no provider outlives its test.
# Every start has a log of its own, a new file name each time (nrun), and win_client opens it for appending: the reports of every provider that a mode starts stay.
# LASTLOG names it for the caller.
nrun=0
runmode() {
	LASTLOG="$1/$2${VAR:+-$VAR}-$((++nrun)).log"
	perl -e 'setpgrp(0, 0); alarm shift; exec @ARGV' "${4:-240}" "$1/win_client" "$2" "$1/dh-provider" "$LASTLOG" ${VAR:+"$VAR"} 9>&- > "$3" 2>&1 &
	local pid=$!
	[ "${NOWATCH:-}" = 1 ] || ( while kill -0 "$pid" 2>/dev/null; do sleep 1; done; kill -KILL -- "-$pid" 2>/dev/null ) 9>&- > /dev/null 2>&1 &
	wait "$pid"
}
# A sanitizer report or a provider that ended by itself is a failure whatever the case lines say: the test program's stderr goes to the provider's log, and UBSan does not end
# a program. Both files are searched after every mode, green or red. PROVIDER DIED is only printed for an end that the test did not cause (kill_provider says so).
scan() { # OUT LOG MODE
	local hit; hit=$(grep -h -m3 -E 'Sanitizer|runtime error:' "$1" "$2" 2>/dev/null | cut -c1-160)
	[ -z "$hit" ] || { echo "FAIL $3: a sanitizer report: $hit"; bad=$((bad + 1)); }
	hit=$(grep -m1 '^PROVIDER DIED' "$1" 2>/dev/null)
	[ -z "$hit" ] || { echo "FAIL $3: $hit"; bad=$((bad + 1)); }
}
# plant MODE FILE LABEL OLD NEW: a defect that only a sanitizer sees, in a build whose provider has the sanitizer too (also TSan): caught when the scan finds its report, whatever
# the case lines say. It proves that the scan can turn a run red in which every case is ok.
plant() {
	local m=$1 file=$2 label=$3 dir="$RUN/plant-$((++nm))" ok hit
	local -a PSAN=(${SAN[@]+"${SAN[@]}"})
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$4" "$5" || { echo "FAIL harness: plant $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" || { echo "NOT CAUGHT (does not build): $label: $(head -5 "$dir/build.log")"; bad=$((bad + 1)); return; }
	runmode "$dir" "$m" "$dir/out" 120
	ok=$(grep -c '^ok ' "$dir/out")
	hit=$(grep -h -m1 -E 'Sanitizer|runtime error:' "$dir/out" "$LASTLOG" 2>/dev/null | cut -c1-100)
	if [ -n "$hit" ]; then echo "caught: $label ($ok case lines ok, report: $hit)"; else echo "NOT CAUGHT: $label ($ok case lines ok)"; bad=$((bad + 1)); fi
}
# own PID: 0 when the process is alive and its command line names this run's directory (a reused id is not ours); the reap section ends only such ids
own() { local c; [ "${1:-0}" -gt 1 ] 2>/dev/null || return 1; c=$(ps -o command= -p "$1" 2>/dev/null) || return 1; case "$c" in *"$SRC/"*) return 0 ;; esac; return 1; }
section() { # mode expected_cases
	local m=$1 want=$2 out="$RUN/out-$1${VAR:+-$VAR}" rc sd=${SD:-$SRC}
	echo "== $m${VAR:+ $VAR} ($ARCH${SAN[*]:+ ${SAN[*]}})"
	if [ ! -x "$sd/win_client" ]; then build "$sd" || { echo "FAIL build: $(head -8 "$sd/build.log")"; bad=$((bad + 1)); return; }; fi
	runmode "$sd" "$m" "$out"; rc=$?
	local lg="$LASTLOG"
	grep -v '^ok ' "$out" | grep -v '^CASES'
	scan "$out" "$lg" "$m${VAR:+ $VAR}"
	local got; got=$(grep -c '^ok ' "$out"); n=$((n + got))
	[ $rc -eq 0 ] && [ "$got" -eq "$want" ] || { echo "FAIL $m: exit $rc, $got ok cases, expected $want"; grep -m3 -E 'Sanitizer|SUMMARY|FATAL' "$out" "$lg"; bad=$((bad + 1)); }
	grep -q '^CASES' "$out" || { echo "FAIL $m: ended early"; bad=$((bad + 1)); }
	echo "$m: $got cases ok"
}
# mut MODE FILE EXPECT OLD NEW [OLD NEW]: one mutation, built fresh; caught if the mode fails with a line "FAIL EXPECT..."
# masan: the same under AddressSanitizer, caught by a memory error report (a use count that is missing)
mut() {
	[ $MUTS = 1 ] || return 0
	local m=$1 file=$2 expect=$3; shift 3; local dir="$RUN/mut-$((++nm))" rc
	[ "$expect" = ASAN ] && [ "${SAN[*]:-}" != "-fsanitize=address" ] && return 0 # needs --san address
	python3 -I "$MUT" "$SRC" "$dir" "$file" "$@" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
	build "$dir" || { echo "NOT CAUGHT (does not build): $expect: $(head -5 "$dir/build.log")"; bad=$((bad + 1)); return; }
	runmode "$dir" "$m" "$dir/out" 120; rc=$?
	if [ "$expect" = ASAN ]; then
		if [ $rc -ne 137 ] && grep -q "ERROR: AddressSanitizer" "$dir/out" "$LASTLOG"; then echo "caught (AddressSanitizer): $file"; else echo "NOT CAUGHT: $file (rc $rc)"; bad=$((bad + 1)); fi
	elif [ $rc -eq 1 ] && grep -q "^FAIL $expect" "$dir/out"; then echo "caught: $expect"
	else echo "NOT CAUGHT: $expect (rc $rc)"; bad=$((bad + 1)); fi
}
W=dh_client_window.c
for s in "${SECTIONS[@]}"; do
	case $s in
	api)
		section api 60
		mut api $W "destroy: the mapping is gone" '	dh_cchan_remove(conn, win); // first' '	// first'
		mut api $W "set: 513 bytes" 'buf_bytes > DHW_TITLE_MAX || (buf_bytes && !utf8))) return buf_bytes > DHW_TITLE_MAX ? DH_E_TOO_BIG : DH_E_INVAL;' 'buf_bytes > DHW_TITLE_MAX || (buf_bytes && !utf8))) return DH_E_INVAL;'
		mut api $W "destroy: win 0" '	if (!win) return DH_E_INVAL; // the queue' '	// the queue'
		mut api $W "screen_info: index 0" 'q.body.handle = ((const wst *)dh_cchan_kind(c))->handle; q.body.index = index;' 'q.body.handle = 0; q.body.index = index;'
		;;
	present)
		section present 52
		mut present dh_window_shm.h "present: stride_px counts pixels" '> src_bytes) return DH_E_INVAL;' '> src_bytes * 4ull) return DH_E_INVAL;'
		mut present dh_window_shm.h "present: a stride of w + 3" '((uint64_t)(h - 1) * sp + w) * 4' '((uint64_t)(h - 1) * sp * 4 + w) * 4'
		mut present dh_window_shm.h "present: a size that wraps in 32 bits" '(((uint64_t)(h - 1) * sp + w) * 4)' '(uint64_t)(uint32_t)(((h - 1) * sp + w) * 4)'
		mut present $W "present: an unknown flag" 'd.flags & ~DH_PRESENT_NOTIFY ? DH_E_INVAL : dh_conn_check(conn, 1)' 'dh_conn_check(conn, 1)'
		mut present $W "present: PRESENT_DONE arrives" '		if (r == DH_OK) dh_cchan_ring(c, 0); // after the unlock; a dead provider shows at the next call' '		(void)0;'
		mut present $W "present: NULL rects with 17 is INVAL first" '	if (!rects && n_rects) return DH_E_INVAL;
	if (n_rects > DH_MAX_RECTS) return DH_E_LIMIT;' '	if (n_rects > DH_MAX_RECTS) return DH_E_LIMIT;
	if (!rects && n_rects) return DH_E_INVAL;'
		mut present $W "present: win 0" 'if (!pd || !pixels || !win) return DH_E_INVAL;' 'if (!pd || !pixels) return DH_E_INVAL;'
		mut present dh_window_shm.h "present: only the rect was copied" 'int full = n_rects == 0 ||' 'int full = 1 ||'
		;;
	events)
		section events 36
		mut events $W "1000 events through the 256 of the ring" '			dh_cchan_ring(c, 0); // after every release of ring space, so a provider with events waiting learns of it' '			(void)0;'
		mut events $W "next_event: nothing waiting, timeout 0" 'r = dh_cchan_wait(c, 0, !end' 'r = dh_cchan_wait(c, 1, !end'
		mut events $W "hostile events: invalid characters count as 0" '		if (e->x && !dhw_scalar_ok((uint32_t)e->x)) e->x = 0;' ''
		mut events $W "hostile events: KEY_UP carries no character" '} else if (t == DH_EV_KEY_UP) e->x = e->y = 0;' '} else if (t == DH_EV_KEY_UP) e->x = 0;'
		mut events $W "hostile events: TEXT that is no scalar is 0" 'else if (t == DH_EV_TEXT && !dhw_scalar_ok(e->code)) e->code = 0;' ''
		mut events $W "hostile events: a modifier key has no character and no REPEAT" '{ e->x = e->y = 0; e->flags &= ~DH_EVF_REPEAT; }' '{ e->x = e->y = 0; }'
		mut events $W "hostile events: invalid characters count as 0" '	e->flags &= DH_EVF_REPEAT | DH_EVF_INSIDE;' ''
		mut events $W "hostile events: the unknown, misplaced and out of range ones are dropped" 'if (s->is_queue ? !dhw_type_for_queue(t) : !(dhw_type_for_window(t) || t == DH_EV_PRESENT_DONE)) return 0;' ''
		mut events $W "hostile events: the unknown, misplaced and out of range ones are dropped" '|| !dhw_scale_valid(e->code)) return 0;' '|| 0) return 0;'
		mut events $W "hostile ring: a head that runs away" 'r ? DH_E_PROVIDER : n ?' 'r ? 0 : n ?'
		mut events $W "mouse: a button above 31, a SCROLL of 0 and a FOCUS of 77 are dropped" 'else if (t == DH_EV_SCROLL ? e->code == 0 : e->code > 31) return 0;' 'else if (t == DH_EV_SCROLL ? e->code == 0 : 0) return 0;'
		mut events $W "mouse: a button above 31, a SCROLL of 0 and a FOCUS of 77 are dropped" 'else if (t == DH_EV_SCROLL ? e->code == 0 : e->code > 31) return 0;' 'else if (t == DH_EV_SCROLL ? 0 : e->code > 31) return 0;'
		mut events $W "mouse: a button above 31, a SCROLL of 0 and a FOCUS of 77 are dropped" '} else if (t == DH_EV_FOCUS && e->code > 1) return 0;' '} else if (0) return 0;'
		mut events $W "mouse: x is clamped to the largest size of the window" 'e->x = e->x < 0 ? 0 : e->x > mx ? mx : e->x;' '(void)mx;'
		mut events $W "mouse: y is clamped to the largest size of the window" 'e->y = e->y < 0 ? 0 : e->y > my ? my : e->y;' '(void)my;'
		mut events $W "mouse: the button of MOUSE_MOVE is 0" 'if (t == DH_EV_MOUSE_MOVE) e->code = 0;' 'if (t == DH_EV_MOUSE_MOVE) (void)0;'
		mut events $W "mouse: a click in the area of a window that its program made larger arrives at its true position" 'int32_t mx = (int32_t)(s->max_w - 1), my = (int32_t)(s->max_h - 1);' 'int32_t mx = 31, my = 23;'
		;;
	thread)
		section thread 4
		# the use count: the presenter lets go of its record right after looking up the region and then loses time, so a destroy in that window unmaps under its copy
		mut thread $W ASAN ': dh_conn_check(conn, 1);
	if (r == DH_OK && (r = dh_cchan_region(c, 1, &a)) == DH_OK) {' ': dh_conn_check(conn, 1);
	if (r == DH_OK && (r = dh_cchan_region(c, 1, &a)) == DH_OK && (dh_cchan_leave(c), spin(), 1)) {' '		if (r == DH_OK) dh_cchan_ring(c, 0); // after the unlock; a dead provider shows at the next call
	}
	dh_cchan_leave(c);' '		if (r == DH_OK) dh_cchan_ring(c, 0); // after the unlock; a dead provider shows at the next call
	}
	(void)0;' 'int32_t dh_present(' 'static void spin(void) { for (int i = 0; i < 300000; i++) sched_yield(); }
int32_t dh_present('
		mut thread $W "two threads first on a connection" '	pthread_mutex_lock(qm); // two threads that are first: one opens, the other finds it' '	'
		;;
	lock)
		section lock 8
		mut lock $W "a destroy ends a present that waits for the lock: DH_E_HANDLE" '	if (dh_cchan_closing(x->c)) return DH_E_HANDLE;
' ''
		mut lock $W "a lock that is never released: DH_E_TIMEOUT" 'if (t - x->start >= 2000000000ull) return DH_E_TIMEOUT;' 'if (t - x->start >= 200000000000ull) return DH_E_TIMEOUT;'
		;;
	two)
		section two 4
		mut two $W "two presenters mixed: " '		if (!pthread_mutex_trylock(&s->pmu)) return DH_OK;' '		pthread_mutex_trylock(&s->pmu); return DH_OK;'
		;;
	overflow)
		section overflow 8
		mut overflow $W "a flood of dropped events: the call ends with DH_E_PROVIDER" 'if (++dropped > 4 * DHW_RING_N)' 'if (++dropped > 0x7ffffff0u)'
		mut overflow $W "a guest that never reads: the provider ends the connection, its injects end with DH_E_DISCONNECTED" 'return r == DH_E_DISCONNECTED && dh_cchan_closing(c) ? DH_E_HANDLE : r;' 'return r == DH_E_DISCONNECTED ? DH_E_HANDLE : r;'
		;;
	kill)
		section kill 13
		mut kill $W "next_event with a wait for ever after the provider died" '		if (r != DH_OK) break;
	}' '		if (r != DH_OK) { r = DH_E_TIMEOUT; break; }
	}'
		mut kill $W "a broken ring and a dead provider: DH_E_PROVIDER_GONE" 'return g ? g : DH_E_PROVIDER; }' '(void)g; return DH_E_PROVIDER; }'
		mut kill $W "screen_info after the provider died" '	int32_t r = dh_call(conn, q, rsize, 0, m);
	return r == DH_E_DISCONNECTED' '	int32_t r = dh_call(conn, q, rsize, 0, m);
	if (r == DH_E_PROVIDER_GONE) r = DH_E_PROVIDER;
	return r == DH_E_DISCONNECTED'
		mut kill $W "present after the provider died" 'int32_t r = d.flags & ~DH_PRESENT_NOTIFY ? DH_E_INVAL : dh_conn_check(conn, 1);' 'int32_t r = d.flags & ~DH_PRESENT_NOTIFY ? DH_E_INVAL : DH_OK;'
		;;
	killwait)
		section killwait 2
		mut killwait $W "a wait for ever when the provider is killed" '		if (r != DH_OK) break;
	}' '		if (r != DH_OK) { r = DH_E_TIMEOUT; break; }
	}'
		;;
	killlock)
		section killlock 3
		mut killlock $W "a present waiting for the lock when the provider is killed" '	if (t >= x->ping_at) { x->ping_at = t + 100000000ull; int32_t r = dh_conn_check(x->conn, 1); if (r) return r; }' ''
		;;
	multi)
		section multi 15
		mut multi $W "two windows: B still works" 'DH_MSG_WIN_INJECT; q.body.handle = s->handle;' 'DH_MSG_WIN_INJECT; q.body.handle = 0;'
		;;
	fake)
		# a provider that lies in its reply to CREATE: the window kind's open with one field of the reply changed (windows only, not the queue)
		fakeinfo() { case $1 in
			size) old='r->body[2] = w->region.size;' new='r->body[2] = is_queue ? w->region.size : w->region.size + DHW_OFF_PIXELS;' ;;
			small) old='r->body[2] = w->region.size;' new='r->body[2] = is_queue ? w->region.size : w->region.size - DHW_OFF_PIXELS;' ;;
			entry) old='r->ports[0].name = w->region.entry;' new='r->ports[0].name = is_queue ? w->region.entry : w->bell.tx;' ;;
			screen) old='100, 60000, 0, 0, 1440, 900 }' new='100, 60000, 0, 0, 99999, 900 }' ;;
			bell) old='r->ports[1].name = w->bell.tx;' new='r->ports[1].name = is_queue ? w->bell.tx : MACH_PORT_NULL;' ;;
			esac; }
		for v in size small entry bell screen; do
			cnt=7; [ $v = screen ] && cnt=4
			fakeinfo $v; SD="$RUN/fake-$v"; VAR=$v
			python3 -I "$MUT" "$SRC" "$SD" dh_window.c "$old" "$new" || { echo "FAIL harness: fake $v does not apply"; bad=$((bad + 1)); continue; }
			section fake $cnt
		done
		SD=; VAR=
		# mutations of the client, each run against the variants it must catch: MODE-VARIANT OLD NEW
		fmut() {
			[ $MUTS = 1 ] || return 0
			local v=$1 label=$2 o=$3 nw=$4 m="$RUN/fm-$((++nm))" rc
			fakeinfo $v
			python3 -I "$MUT" "$SRC" "$m" dh_client_window.c "$o" "$nw" && python3 -I "$MUT" "$m" "$m.v" dh_window.c "$old" "$new" || { echo "FAIL harness: mutation $nm does not apply"; bad=$((bad + 1)); return; }
			build "$m.v" || { echo "NOT CAUGHT (does not build): $label: $(head -5 "$m.v/build.log")"; bad=$((bad + 1)); return; }
			VAR=$v runmode "$m.v" fake "$m.out"; rc=$?
			if [ $rc -eq 1 ] && grep -q "^FAIL fake $v: " "$m.out"; then echo "caught: $label ($v)"; else echo "NOT CAUGHT: $label ($v, rc $rc)"; bad=$((bad + 1)); fi
		}
		fmut size "a failed create destroys the provider's window" 'if (handle && !dup) destroy_remote(conn, handle);' ''
		fmut size "the region size is checked against the promised one" 'handle && body[2] == want &&' 'handle &&'
		fmut small "a smaller region is refused too" 'handle && body[2] == want &&' 'handle &&'
		fmut entry "a refused add fails the create" 'if (r != DH_E_HANDLE) r = DH_E_PROVIDER;' 'if (r != DH_E_HANDLE) r = DH_OK;'
		fmut bell "a reply without a doorbell is refused" 'MACH_PORT_VALID(pbell) && (s = calloc' '(s = calloc'
		;;
	reap)
		# the test is killed with KILL in the middle of a run: the provider it spawned, and a child that ignores every signal but KILL, must be gone a few seconds later
		echo "== reap ($ARCH)"
		build "$SRC" || { echo "FAIL build: $(head -8 "$SRC/build.log")"; bad=$((bad + 1)); continue; }
		for w in 0 1; do
			[ $w = 1 ] && { [ $MUTS = 1 ] || continue; }
			if [ $w = 1 ]; then NOWATCH=1 runmode "$SRC" reap "$RUN/reap$w.out" 120 & else runmode "$SRC" reap "$RUN/reap$w.out" 120 & fi
			rp=$!
			for _ in $(seq 1 100); do grep -q '^PIDS' "$RUN/reap$w.out" 2>/dev/null && break; sleep 0.2; done
			set -- $(grep -m1 '^PIDS' "$RUN/reap$w.out" 2>/dev/null); tp=${2:-0}; pp=${3:-0}; cp=${4:-0}; sleep 3
			own "$tp" && kill -KILL "$tp" 2>/dev/null; wait $rp 2>/dev/null; sleep 3
			left=0; for q in $tp $pp $cp; do ! own "$q" || left=$((left + 1)); done
			if [ $w = 0 ]; then
				if [ "$left" -eq 0 ]; then echo "ok   reap: no provider and no signal-proof child outlives a test that is killed with KILL"; n=$((n + 1)); else echo "FAIL reap: $left processes outlived the test"; bad=$((bad + 1)); fi
			else
				if [ "$left" -gt 0 ]; then echo "caught: without the watcher the processes stay (reap)"; else echo "NOT CAUGHT: without the watcher the processes also go (reap)"; bad=$((bad + 1)); fi
			fi
			for q in $pp $cp $tp; do ! own "$q" || kill -KILL "$q" 2>/dev/null; done # only ids of this run, and only while they still are ours
		done
		;;
	foreign)
		# red until the common client files tag a channel with its kind (audio's M1); the mutation is the missing check itself
		section foreign 8
		mut foreign $W "foreign: dh_present is DH_E_HANDLE" '	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_WINDOW);
	if (!c) return DH_E_HANDLE;
	wst *s = dh_cchan_kind(c);
	dh_present_desc d' '	dh_cchan *c = dh_cchan_enter(conn, win, DH_CK_AUDIO);
	if (!c) return DH_E_HANDLE;
	wst *s = dh_cchan_kind(c);
	dh_present_desc d'
		;;
	fork)
		# red until the channel table has an owner pid (audio's M2)
		section fork 9
		mut fork $W "fork: a child opens its queue although another thread held a stripe lock at the fork" '	if (dh_fork_hook(qmu_reset)) { *err = DH_E_LIMIT; return NULL; } // before the lock, every time: a fork after the lock but before this would leave the child a locked stripe
' '	(void)qmu_reset;
'
		;;
	plant)
		echo "== plant (${SAN[*]:-no sanitizer})"
		case "${SAN[*]:-}" in
		-fsanitize=thread)
			plant api dh_provider.c "a data race in the provider only" '	int test = 0, offscreen = 0, bad = 0, hostcheck = 0;' '	int test = 0, offscreen = 0, bad = 0, hostcheck = 0;
	{ static volatile int racy; dispatch_group_t g = dispatch_group_create(); for (int i = 0; i < 2; i++) dispatch_group_async(g, dispatch_get_global_queue(0, 0), ^{ for (int j = 0; j < 100000; j++) racy++; }); dispatch_group_wait(g, DISPATCH_TIME_FOREVER); }' ;;
		-fsanitize=undefined)
			plant api dh_provider.c "a signed overflow in the provider only" '	int test = 0, offscreen = 0, bad = 0, hostcheck = 0;' '	int test = 0, offscreen = 0, bad = 0, hostcheck = 0;
	{ volatile int big = 0x7fffffff; big = big + argc; }'
			plant api win_client.c "a signed overflow in the client only" '	setvbuf(stdout, 0, _IOLBF, 0);' '	setvbuf(stdout, 0, _IOLBF, 0);
	{ volatile int big = 0x7fffffff; big = big + argc; }' ;;
		*) echo "ok   nothing planted for this sanitizer" ;;
		esac
		;;
	shipped)
		[ -x "$SRC/win_client" ] || build "$SRC" || { echo "FAIL build: $(head -8 "$SRC/build.log")"; bad=$((bad + 1)); continue; }
		mkdir "$RUN/shipped" && cp "$SRC/win_client" "$RUN/shipped/"
		bash "$D/tools/build_host.sh" "$ARCH" "$RUN/shipped" > "$RUN/shipped/build.log" 2>&1 || { echo "FAIL shipped: $(head -8 "$RUN/shipped/build.log")"; bad=$((bad + 1)); continue; }
		SD="$RUN/shipped" section api 60
		;;
	guest)
		LS="$MLDR/libsystem"
		echo "== guest (native arm64 library)"
		if "$D/tools/build_client.sh" guest "$RUN/guest" > "$RUN/guest.log" 2>&1; then echo "ok   the guest library builds and links, every import is in libSystem.tbd"; n=$((n + 1))
		else echo "FAIL guest build: $(tail -3 "$RUN/guest.log")"; bad=$((bad + 1)); fi
		if nm -u "$RUN/guest/libdarlinghost.dylib" 2> /dev/null | grep -q 'dh_window_create\|_dh_present'; then echo "FAIL guest: a window call is undefined in the library"; bad=$((bad + 1))
		elif nm -gU "$RUN/guest/libdarlinghost.dylib" 2> /dev/null | grep -q '_dh_next_event'; then echo "ok   the guest library exports the window calls"; n=$((n + 1))
		else echo "FAIL guest: dh_next_event is not exported"; bad=$((bad + 1)); fi
		;;
	esac
done
echo "== $n cases ok, $bad failed"
[ $bad -eq 0 ]

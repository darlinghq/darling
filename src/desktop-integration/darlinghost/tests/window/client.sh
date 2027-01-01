#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The window calls of the client library (client/dh_client_window.c), host side: tests/window/win_client.c against a dh-provider process that
# has the window kind, and the native guest library build. One section per mode of win_client, each with its mutations.
# Usage: client.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [api|present|events|thread|lock|overflow|kill|killwait|killlock|multi|fake|reap|guest]...
# One line per case (ok, or FAIL name), then one line per mutation (caught, or NOT CAUGHT). Exit 1 if a case failed, a case count differs from the
# expected one, or a mutation was not caught. A mutation is caught only if the test exits 1 and prints "FAIL <case>": a signal is a harness error.
# The provider is built here from copies: the window kind is added to kinds[] (the shipped dh_channel.c is not changed).
set -uo pipefail
D="$(cd "$(dirname "$0")/../.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"; MS="$MLDR/machsrv"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MUTS=1; SECTIONS=()
usage() { echo "usage: client.sh [--host arm64|x86_64] [--san address|thread|undefined] [--no-mut] [api|present|events|thread|lock|overflow|kill|killwait|killlock|multi|fake|reap|guest]..." >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--san) shift; case "${1:-}" in address | thread | undefined) SAN=(-fsanitize="$1") ;; *) usage ;; esac ;;
	--no-mut) MUTS=0 ;;
	api | present | events | thread | lock | overflow | kill | killwait | killlock | multi | fake | reap | guest) SECTIONS+=("$1") ;;
	*) usage ;;
	esac
	shift
done
[ ${#SECTIONS[@]} -gt 0 ] || SECTIONS=(api present events thread lock overflow kill killwait killlock multi fake reap guest)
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
	clang "${CF[@]}" ${SAN[@]+"${SAN[@]}"} -DDH_HOST_SIDE -I"$d" "$d/win_client.c" "$d"/dh_client{,_region,_window}.c "$d/dh_bootstrap_raw.c" "$d/chan_native.o" \
		"$d"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -lpthread -o "$d/win_client" >> "$d/build.log" 2>&1 || return 1
	codesign -s - -f "$d/dh-provider" "$d/win_client" > /dev/null 2>&1
}
# The test runs in its own process group with the slot's descriptor 9 closed, and a watcher (which has outlived nothing but the test) ends the whole group when the test
# is gone, by the alarm, by KILL or by anything else: the provider it spawned is in the group, so no provider outlives its test.
runmode() {
	perl -e 'setpgrp(0, 0); alarm shift; exec @ARGV' "${4:-240}" "$1/win_client" "$2" "$1/dh-provider" "$1/$2.log" ${VAR:+"$VAR"} 9>&- > "$3" 2>&1 &
	local pid=$!
	[ "${NOWATCH:-}" = 1 ] || ( while kill -0 "$pid" 2>/dev/null; do sleep 1; done; kill -KILL -- "-$pid" 2>/dev/null ) 9>&- > /dev/null 2>&1 &
	wait "$pid"
}
section() { # mode expected_cases
	local m=$1 want=$2 out="$RUN/out-$1${VAR:+-$VAR}" rc sd=${SD:-$SRC}
	echo "== $m${VAR:+ $VAR} ($ARCH${SAN[*]:+ ${SAN[*]}})"
	if [ ! -x "$sd/win_client" ]; then build "$sd" || { echo "FAIL build: $(head -8 "$sd/build.log")"; bad=$((bad + 1)); return; }; fi
	runmode "$sd" "$m" "$out"; rc=$?
	grep -v '^ok ' "$out" | grep -v '^CASES'
	local got; got=$(grep -c '^ok ' "$out"); n=$((n + got))
	[ $rc -eq 0 ] && [ "$got" -eq "$want" ] || { echo "FAIL $m: exit $rc, $got ok cases, expected $want"; grep -m3 -E 'Sanitizer|SUMMARY|FATAL' "$out" "$sd/$m.log"; bad=$((bad + 1)); }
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
		if [ $rc -ne 137 ] && grep -q "ERROR: AddressSanitizer" "$dir/out" "$dir/$m.log"; then echo "caught (AddressSanitizer): $file"; else echo "NOT CAUGHT: $file (rc $rc)"; bad=$((bad + 1)); fi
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
		section events 25
		mut events $W "1000 events through the 256 of the ring" '			dh_cchan_ring(c, 0); // after every release of ring space, so a provider with events waiting learns of it' '			(void)0;'
		mut events $W "next_event: nothing waiting, timeout 0" 'r = dh_cchan_wait(c, 0, !end' 'r = dh_cchan_wait(c, 1, !end'
		mut events $W "hostile events: invalid characters count as 0" '		if (e->x && !dhw_scalar_ok((uint32_t)e->x)) e->x = 0;' ''
		mut events $W "hostile events: KEY_UP carries no character" '} else if (t == DH_EV_KEY_UP) e->x = e->y = 0;' '} else if (t == DH_EV_KEY_UP) e->x = 0;'
		mut events $W "hostile events: TEXT that is no scalar is 0" 'else if (t == DH_EV_TEXT && !dhw_scalar_ok(e->code)) e->code = 0;' ''
		mut events $W "hostile events: a modifier key has no character and no REPEAT" '{ e->x = e->y = 0; e->flags &= ~DH_EVF_REPEAT; }' '{ e->x = e->y = 0; }'
		mut events $W "hostile events: invalid characters count as 0" '	e->flags &= DH_EVF_REPEAT | DH_EVF_INSIDE;' ''
		mut events $W "hostile events: the unknown, misplaced and out of range ones are dropped" 'if (s->is_queue ? !dhw_type_for_queue(t) : !(dhw_type_for_window(t) || t == DH_EV_PRESENT_DONE)) return 0;' ''
		mut events $W "hostile events: the unknown, misplaced and out of range ones are dropped" '|| !dhw_scale_valid(e->code))) return 0;' '|| 0)) return 0;'
		mut events $W "hostile ring: a head that runs away" 'return r ? DH_E_PROVIDER : n ?' 'return r ? 0 : n ?'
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
		mut thread $W "two threads first on a connection" '	pthread_mutex_lock(&qmu); // two threads that are first: one opens, the other finds it' '	'
		;;
	lock)
		section lock 6
		mut lock $W "a lock that is never released: DH_E_TIMEOUT" 'if (t - x->start >= 2000000000ull) return DH_E_TIMEOUT;' 'if (t - x->start >= 200000000000ull) return DH_E_TIMEOUT;'
		;;
	overflow)
		section overflow 6
		mut overflow $W "a guest that never reads: the provider ends the connection, its injects end with DH_E_DISCONNECTED" 'return r == DH_E_DISCONNECTED && dh_cchan_closing(c) ? DH_E_HANDLE : r;' 'return r == DH_E_DISCONNECTED ? DH_E_HANDLE : r;'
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

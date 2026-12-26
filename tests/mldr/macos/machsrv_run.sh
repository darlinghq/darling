#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv server loop and private table (arm64 macOS only): a public-API client and the hostile raw guest run as the child of
# the test-only echo_service, which is machsrv with one private service. Every run is bounded and leaves no process behind.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
require_host_arch arm64 "e2_hostile is a raw arm64 guest with svc stubs and runs in-process under the server"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
PROBES="$HERE/probes/mach"
mkdir -p "$OUT"
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
fail=0; check() { echo "FAIL: $*"; fail=1; }

build_echo() { # SRC_DIR NAME: echo_service from that source into $OUT/NAME
	clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$1" "$1/test/echo_service.c" "$1/machsrv.c" "$1/xpc_lookup.c" "$1/xpc_dict.c" "$1/proxy.c" -o "$OUT/$2" || return 99
}
clang -arch "$HOST_ARCH" -O1 -Wall -Werror -Wno-deprecated-declarations "$HERE/host_lookup.c" -o "$OUT/host_lookup"
clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -lSystem "$PROBES/e2_hostile.c" -o "$OUT/e2_hostile" # arch-lint: guest
codesign -s - -f "$OUT/e2_hostile" 2> /dev/null
build_echo "$SRC" echo_service
no_strays() {
	local s; s="$(ps -axo pid=,command= | grep -F "$OUT/" | grep -v grep || true)"
	[ -z "$s" ] || { echo "FAIL: stray processes: $s"; exit 3; }
}
# serve NAME BIN CHILD ARGS...: stdout to $OUT/NAME.out (the child's), the server log to $OUT/NAME.log
serve() { local n="$1" bin="$2"; shift 2; local rc=0; bound "$OUT/$bin" "$@" > "$OUT/$n.out" 2> "$OUT/$n.log" || rc=$?; echo "$rc" > "$OUT/$n.rc"; }

echo "== machsrv: private name, unknown name, hostile requests"
serve ok echo_service "$OUT/host_lookup" darling.test.echo echo
grep -qx "reply_id=20000000" "$OUT/ok.out" && grep -qx "reply_complex=1" "$OUT/ok.out" && grep -qx "port_nonzero=1" "$OUT/ok.out" || check "private name: $(tr '\n' ' ' < "$OUT/ok.out")"
grep -qx "echo_kr=0" "$OUT/ok.out" && grep -qx "echo_id=8" "$OUT/ok.out" && grep -qx "echo_payload=abcd" "$OUT/ok.out" || check "echo through the returned right: $(tr '\n' ' ' < "$OUT/ok.out")"
grep -q "^lookup status=0 name=darling.test.echo$" "$OUT/ok.log" && grep -qx "child_exit=0" "$OUT/ok.log" || check "server log: $(tr '\n' ' ' < "$OUT/ok.log")"
serve unk echo_service "$OUT/host_lookup" no.such.service
grep -qx "reply_id=20000000" "$OUT/unk.out" && grep -qx "reply_complex=0" "$OUT/unk.out" && grep -qx "error=1102" "$OUT/unk.out" || check "unknown name: $(tr '\n' ' ' < "$OUT/unk.out")"
serve hos echo_service "$OUT/e2_hostile"
[ "$(grep -c '^lookup status=[1-9][0-9]* name=(none)$' "$OUT/hos.log")" = 5 ] || check "hostile: want 5 refused lookups: $(grep lookup "$OUT/hos.log" | tr '\n' ' ')"
[ "$(grep -c '^lookup status=0 name=darling.test.echo$' "$OUT/hos.log")" = 2 ] || check "hostile: the lookups around the hostile ones were not both answered"
grep -q "^rcv kr=10004004$" "$OUT/hos.log" || check "hostile: the 70000-byte message did not hit the receive bound"
grep -qx "final_kr=0x0000000000000000" "$OUT/hos.out" && grep -qx "warmup_kr=0x0000000000000000" "$OUT/hos.out" || check "hostile: warmup or final lookup failed: $(tr '\n' ' ' < "$OUT/hos.out")"
! grep -q evil "$OUT/hos.log" || check "hostile: a malformed name was accepted"
echo "  ok: private name answered (reply id 0x20000000, echo works), unknown name error 1102, 5 hostile lookups refused, server kept serving"
no_strays

echo "== machsrv: allowlist proxy to the real launchd"
export ECHO_ALLOWLIST="$SRC/allowlist.txt"
NC=com.apple.system.notification_center LG=com.apple.system.logger
clang -arch "$HOST_ARCH" -O1 -Wall -Werror "$PROBES/e2_hostclient.c" -o "$OUT/e2_hostclient"
for n in $NC $LG; do # precondition: the real launchd knows both names (this process's own bootstrap port is the real one)
	bound "$OUT/e2_hostclient" "$n" > "$OUT/direct.out" 2> /dev/null; grep -qx "$n kr=0" "$OUT/direct.out" || { echo "FAIL: real launchd does not know $n here"; exit 7; }
done
serve prx echo_service "$OUT/host_lookup" $NC
grep -qx "port_nonzero=1" "$OUT/prx.out" || check "allowed host name not proxied: $(tr '\n' ' ' < "$OUT/prx.out")"
serve ref echo_service "$OUT/host_lookup" $LG
grep -qx "error=1102" "$OUT/ref.out" || check "name outside the allowlist was forwarded: $(tr '\n' ' ' < "$OUT/ref.out")"
serve pad echo_service "$OUT/host_lookup" "$NC@x"
grep -qx "error=1102" "$OUT/pad.out" || check "NUL-padded allowed name was forwarded: $(tr '\n' ' ' < "$OUT/pad.out")"
long="$(perl -e 'print "a" x 255')"
serve lng echo_service "$OUT/host_lookup" "$long"
grep -qx "error=1102" "$OUT/lng.out" || check "255-byte name was not refused: $(tr '\n' ' ' < "$OUT/lng.out")"
REPS=2 serve rel echo_service "$OUT/host_lookup" $NC
[ "$(grep -c '^proxy refs=0$' "$OUT/rel.log")" = 2 ] || check "a proxied right was not released after each reply: $(grep 'proxy refs' "$OUT/rel.log" | tr '\n' ' ')"
echo "  ok: notification_center proxied, logger refused, NUL-padded and 255-byte names refused"
no_strays

probe() { # NAME FILE SED CHECK_FN: the scratch build must fail CHECK_FN
	local d="$OUT/mut_$1"; rm -rf "$d"; cp -R "$SRC" "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	build_echo "$d" "m_$1" || { echo "FAIL: probe $1 did not build"; exit 6; }
	"$4" "m_$1" "$1" && { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught"
	return 0
}
unknown_ok() { serve "$2" "$1" "$OUT/host_lookup" no.such.service; grep -qx "error=1102" "$OUT/$2.out"; }
good_ok() { serve "$2" "$1" "$OUT/host_lookup" darling.test.echo; grep -qx "reply_id=20000000" "$OUT/$2.out"; }
proxied_ok() { serve "$2" "$1" "$OUT/host_lookup" $NC; grep -qx "port_nonzero=1" "$OUT/$2.out"; }
refused_ok() { serve "$2" "$1" "$OUT/host_lookup" $LG; grep -qx "error=1102" "$OUT/$2.out"; }
leak_ok() { REPS=2 serve "$2" "$1" "$OUT/host_lookup" $NC; [ "$(grep -c '^proxy refs=0$' "$OUT/$2.log")" = 2 ]; }
echo "== deletion and mutation probes (each must be caught)"
probe noerror machsrv.c 's/xl_reply_error(reply, sizeof reply, rp, MACHSRV_BAD_NAME, getpid())/0/' unknown_ok
probe rcvsize machsrv.c 's/MACH_RCV_TIMEOUT, 0, sizeof m, s->set/MACH_RCV_TIMEOUT, 0, 64, s->set/' good_ok
probe leak machsrv.c 's/mach_port_deallocate(mach_task_self(), proxied);/;/' leak_ok
probe emptyallow proxy.c 's/if (!strcmp(s->allow\[i\], name)) found = 1;/;/' proxied_ok
probe defaultallow proxy.c 's/if (!found) return MACH_PORT_NULL;/if (found) return MACH_PORT_NULL;/' refused_ok
no_strays
[ "$fail" = 0 ] && echo "machsrv_run OK"

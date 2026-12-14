#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv server loop and private table (arm64 macOS only): a public-API client and the hostile raw guest run as the child of
# the test-only echo_service, which is machsrv with one private service. Every run is bounded and leaves no process behind.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
PROBES="$HERE/probes/mach"
mkdir -p "$OUT"
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
fail=0; check() { echo "FAIL: $*"; fail=1; }

build_echo() { # SRC_DIR NAME: echo_service from that source into $OUT/NAME
	clang -arch arm64 -O1 -Wall -Werror -I"$1" "$1/test/echo_service.c" "$1/machsrv.c" "$1/xpc_lookup.c" -o "$OUT/$2" || return 99
}
clang -arch arm64 -O1 -Wall -Werror -Wno-deprecated-declarations "$HERE/host_lookup.c" -o "$OUT/host_lookup"
clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -lSystem "$PROBES/e2_hostile.c" -o "$OUT/e2_hostile"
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
echo "== deletion and mutation probes (each must be caught)"
probe noerror machsrv.c 's/xl_reply_error(reply, sizeof reply, rp, MACHSRV_BAD_NAME, getpid())/0/' unknown_ok
probe rcvsize machsrv.c 's/MACH_RCV_TIMEOUT, 0, sizeof m, s->set/MACH_RCV_TIMEOUT, 0, 64, s->set/' good_ok
no_strays
[ "$fail" = 0 ] && echo "machsrv_run OK"

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv register, check_in and --lock end to end (arm64 macOS only), bounded, no process left behind. Register and check_in replies
# are ours: this proves the server agrees with itself, not with a real launchd.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
OUT="${OUT:-$REPO/build-macos/tests}/machsrv_m1"; SRC="${MACHSRV_DIR:-$REPO/src/startup/mldr/macos/machsrv}"
mkdir -p "$OUT"
bound() { perl -e 'alarm 30; exec @ARGV' -- "$@"; }
fail=0; check() { echo "FAIL: $*"; fail=1; }
kv() { grep -qx "$2=0x$(printf '%016x' "$3")" "$1"; } # FILE KEY VALUE
no_strays() {
	local s; s="$(ps -axo pid=,command= | grep -F "$OUT/" | grep -v grep || true)"
	[ -z "$s" ] || { echo "FAIL: stray processes: $s"; exit 3; }
}
build_seed() { clang -arch arm64 -O1 -Wall -Werror -I"$1" "$1/test/seed_service.c" "$1/machsrv.c" "$1/xpc_lookup.c" "$1/xpc_dict.c" "$1/proxy.c" -o "$OUT/$2" || return 99; }
clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -I"$HERE" -lSystem "$HERE/machsrv_e5_register.c" -o "$OUT/e5"
codesign -s - -f "$OUT/e5" 2> /dev/null
build_seed "$SRC" seed_service
export SEED_ALLOWLIST="$SRC/allowlist.txt"
serve() { local n="$1" bin="$2"; shift 2; local rc=0; bound "$OUT/$bin" darling.test.m1.seed "$@" > "$OUT/$n.out" 2> "$OUT/$n.log" || rc=$?; echo "$rc" > "$OUT/$n.rc"; }

full_ok() { # BIN NAME: the full guest flow against that server build; the guest's lines in $OUT/NAME.out, the server's in NAME.log
	serve "$2" "$1" "$OUT/e5"
	local o="$OUT/$2.out" ok=1 k
	[ "$(cat "$OUT/$2.rc")" = 0 ] || return 1
	for k in register_kr=0 register_error=0 register_complex=0 lookup_kr=0 lookup_is_registered_port=1 duplicate_error=44d child_exit_status=0 \
		child_lookup_kr=0 child_ping_kr=0 child_message_id=7fff0011 no_port_key_error=44e wrong_type_error=44e one_descriptor_error=44e \
		receive_right_descriptor_error=44e refused_names_not_stored_error=44e register_after_hostile_error=0 check_in_kr=0 \
		check_in_port_nonzero=1 check_in_disposition=10 check_in_port_is_receive=1 check_in_twice_error=44f check_in_of_registered_error=44e \
		lookup_seed_is_checked_in_port=1 self_ping_kr=0 self_message_id=7fff0012 shadow_register_error=0 shadow_lookup_is_registered_port=1 \
		unknown_error=44e; do
		kv "$o" "${k%%=*}" "0x${k#*=}" || { echo "  missing ${k%%=*}"; ok=0; }
	done
	[ "$ok" = 1 ]
}
echo "== machsrv M1: raw guest register, lookup, check_in"
full_ok seed_service full || { echo "FAIL: guest flow: $(tr '\n' ' ' < "$OUT/full.out")"; head -c 800 "$OUT/full.log"; exit 4; }
name="$(sed -n 's/^reg_name=//p' "$OUT/full.out")"
grep -qx "register status=0 name=$name" "$OUT/full.log" || check "server log lacks the register of $name"
[ "$(grep -c '^register status=[1-9]' "$OUT/full.log")" = 4 ] || check "want 4 refused register requests in the server log"
! grep -q "^proxy refs=" "$OUT/full.log" || check "a lookup was forwarded to the real launchd"
echo "  ok: registered name found by the guest and by its forked child (message delivered), duplicate 1101, 4 hostile registers refused, check_in hands out a receive right once (1103 after), an allowlisted name registered by the guest is never forwarded"
no_strays
serve ghost seed_service "$OUT/e5" ghost "$name"
kv "$OUT/ghost.out" ghost_error 0x44e && kv "$OUT/ghost.out" ghost_port_nonzero 0 || check "a fresh server knew $name: $(tr '\n' ' ' < "$OUT/ghost.out")"
echo "  ok: a fresh server does not know the name"
no_strays

probe() { # NAME FILE SED: the guest flow must fail against the mutated server
	local d; d="$(mktemp -d "$OUT/mut_$1.XXXXXX")"; cp -R "$SRC/." "$d"
	sed -i '' -e "$3" "$d/$2"
	cmp -s "$SRC/$2" "$d/$2" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	build_seed "$d" "m_$1" || { echo "FAIL: probe $1 did not build"; exit 6; }
	full_ok "m_$1" "pm_$1" > /dev/null && { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught"
	return 0
}
echo "== deletion and mutation probes (each must be caught)"
probe noregister machsrv.c 's/svc \&\& (m.h.msgh_id == XL_REGISTER_ID || /svc \&\& (/'
probe shadow machsrv.c 's/if (!found \&\& st == XL_OK) found = proxied = machsrv_proxy(s, name);/if (st == XL_OK \&\& (proxied = machsrv_proxy(s, name))) found = proxied;/'
no_strays
[ "$fail" = 0 ] && echo "machsrv_m1_run OK"

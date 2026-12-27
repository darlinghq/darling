#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# machsrv register, check_in and --lock end to end (arm64 macOS only), bounded, no process left behind. Register and check_in replies
# are ours: this proves the server agrees with itself, not with a real launchd.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
. "$HERE/../../../src/startup/mldr/macos/host/host_arch.sh"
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
build_seed() { clang -arch "$HOST_ARCH" -O1 -Wall -Werror -I"$1" "$1/test/seed_service.c" "$1/machsrv.c" "$1/xpc_lookup.c" "$1/xpc_dict.c" "$1/proxy.c" -o "$OUT/$2" || return 99; }
clang -arch arm64 -O1 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Werror -nostdlib -Wl,-e,_main -I"$HERE" -lSystem "$HERE/machsrv_e5_register.c" -o "$OUT/e5" # arch-lint: guest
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

echo "== machsrv --lock: one helper per lock file"
PIDS=""
cleanup() { for p in $PIDS; do kill -9 "$p" 2> /dev/null || true; done; }
trap cleanup EXIT
lock_ok() { # BIN NAME: two helpers on one lock, then a start after a SIGKILLed helper whose guest is still alive; sets $why
	local bin="$1" L="$OUT/$2.lock" a b ra=0 rb=0 hp gp="" i r3=0
	why=""
	bound "$bin" --lock "$L" --run /bin/sleep 2 > /dev/null 2>&1 & a=$!
	bound "$bin" --lock "$L" --run /bin/sleep 2 > /dev/null 2>&1 & b=$!
	wait "$a" || ra=$?; wait "$b" || rb=$?
	[ "$(printf '%s\n' "$ra" "$rb" | sort | tr '\n' ' ')" = "0 5 " ] || { why="two helpers on one lock exited $ra and $rb, want one 0 and one 5"; return 1; }
	perl -e 'alarm 30; exec @ARGV' -- "$bin" --lock "$L" --run /bin/sleep 8 > /dev/null 2>&1 & hp=$!
	PIDS="$PIDS $hp"
	for i in $(seq 1 50); do gp="$(ps -axo pid=,ppid= | awk -v p="$hp" '$2 == p { print $1 }')"; [ -z "$gp" ] || break; sleep 0.1; done
	[ -n "$gp" ] || { why="the helper started no guest"; return 1; }
	PIDS="$PIDS $gp"
	kill -9 "$hp"; wait "$hp" 2> /dev/null || true
	kill -0 "$gp" 2> /dev/null || { why="the guest died with the helper"; return 1; }
	bound "$bin" --lock "$L" --run /usr/bin/true > /dev/null 2>&1 || r3=$?
	kill -9 "$gp" 2> /dev/null || true
	for i in $(seq 1 50); do kill -0 "$gp" 2> /dev/null || break; sleep 0.1; done
	[ "$r3" = 0 ] || { why="a start while the old guest lives exited $r3: the guest kept the lock"; return 1; }
}
build_real() { "$1/build.sh" "$1" "$2" > "$2.build" 2>&1; } # SRC OUTDIR
build_real "$SRC" "$OUT/real" || { echo "FAIL: machsrv build"; cat "$OUT/real.build"; exit 2; }
lock_ok "$OUT/real/machsrv" lock || { echo "FAIL: $why"; exit 4; }
echo "  ok: of two helpers on one lock one serves and one exits 5; after a SIGKILLed helper the lock is free while its guest lives"
no_strays
lock_probe() { # NAME SED: the lock test must fail against the mutated helper
	local d; d="$(mktemp -d "$OUT/mut_$1.XXXXXX")"; cp -R "$SRC/." "$d"
	sed -i '' -e "$2" "$d/machsrv_main.c"
	cmp -s "$SRC/machsrv_main.c" "$d/machsrv_main.c" && { echo "FAIL: probe $1 changed nothing"; exit 6; }
	build_real "$d" "$d/obj" || { echo "FAIL: probe $1 did not build"; exit 6; }
	lock_ok "$d/obj/machsrv" "lk_$1" && { echo "FAIL: probe $1 was not caught"; exit 6; }
	echo "  ok: probe $1 caught ($why)"
	return 0
}
lock_probe nolock 's/if (flock(fd, LOCK_EX | LOCK_NB)) {/if (0) {/'
lock_probe blocking 's/LOCK_EX | LOCK_NB/LOCK_EX/'
lock_probe cloexec 's/O_CREAT | O_RDWR | O_CLOEXEC/O_CREAT | O_RDWR/'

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

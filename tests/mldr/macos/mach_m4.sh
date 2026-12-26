#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Mach M4: sibling rendezvous under machsrv --run ... --also ..., posix_spawn inheritance matrix,
# multi-child SIGTERM forwarding, and 4 mutation probes. Needs /bin/ps for child checks.
. "$(dirname "$0")/mach_common.sh"
MS="$REPO/src/startup/mldr/macos/machsrv"
DYLD_DIR="$REPO/src/startup/mldr/macos/dyld-port"
DYLD_OUT="${DYLD_OUT:-$REPO/build-macos/dyld/out}"
M4="$OUT/mach_m4"; MO="$M4/srv"; R="$M4/root"
mkdir -p "$MO" "$R/usr/lib" "$R/app"
mach_build

PIDS=""
cleanup() { for p in $PIDS; do kill -9 "$p" 2>/dev/null || true; done; }
trap cleanup EXIT
alive() { kill -0 "$1" 2>/dev/null; }
wait_gone() { local i; for i in $(seq 1 "$2"); do alive "$1" || return 0; sleep 0.2; done; return 1; }
bound45() { perl -e 'alarm 45; exec @ARGV' -- "$@"; }

"$MS/build.sh" "$MS" "$MO/real" >"$MO/real.build" 2>&1 || { cat "$MO/real.build"; exit 2; }
MACHSRV="$MO/real/machsrv"

CF=(-arch arm64 -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$REPO/src/startup/mldr")
clang "${CF[@]}" -c "$MLDR/macho_map.c" -o "$M4/macho_map.o"
clang "${CF[@]}" -c "$MLDR/gmem.c" -o "$M4/gmem.o"
clang "${CF[@]}" -c "$DYLD_DIR/launch.c" -o "$M4/launch.o"
[ -z "$(nm -u "$M4/gmem.o")" ] && [ -z "$(nm -u "$M4/macho_map.o" | grep -v _gmem_)" ] &&
	[ -z "$(nm -u "$M4/launch.o" | grep -Ev '^(_macho_|_mach_msg$|_mach_msg_overwrite$|_task_get_special_port$|_task_set_special_port$|_semaphore_create$|_semaphore_destroy$|_host_get_special_port$|_host_request_notification$|_mach_port_request_notification$|_mach_make_memory_entry_64$|_thread_policy$|_mach_vm_map$|_mach_vm_remap$|_pthread_create$|_pthread_attr_init$|_pthread_attr_destroy$|_pthread_attr_setstacksize$|_pthread_join$|_pthread_detach$|_pthread_exit$|_pthread_self$|_malloc$|_free$)')" ] ||
	{ echo "FAIL: launch.o undefined symbols"; nm -u "$M4/launch.o"; exit 5; }
clang -arch arm64 -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$M4/macho_map.o" "$M4/gmem.o" "$M4/launch.o" -o "$M4/launch"
codesign -s - -f "$M4/launch" 2>/dev/null

if [ ! -x "$DYLD_OUT/dyld" ]; then
	"$DYLD_DIR/build.sh" >"$M4/dyld.build" 2>&1 || { tail -20 "$M4/dyld.build"; exit 2; }
fi
cp "$DYLD_OUT/dyld" "$M4/dyld"; codesign -s - -f "$M4/dyld" 2>/dev/null

clang -arch arm64 -O2 -fno-stack-protector -ffreestanding -fno-builtin -Wall -Wextra -Werror -nostdlib \
	-Wl,-e,_main -Wl,-no_fixup_chains -L"$MD/tbd" -lSystem -I"$HERE" "$HERE/mach_m4_guest.c" -o "$R/app/m4_guest"
codesign -s - -f "$R/app/m4_guest" 2>/dev/null
[ "$(otool -L "$R/app/m4_guest" | tail -n +2 | wc -l | tr -d ' ')" = 1 ] &&
	otool -L "$R/app/m4_guest" | grep -q '^	/usr/lib/libSystem.B.dylib ' ||
	{ echo "FAIL: m4_guest has unexpected dependencies"; otool -L "$R/app/m4_guest"; exit 5; }
cp "$MD/libSystem.B.dylib" "$R/usr/lib/libSystem.B.dylib"
R="$(cd "$R" && pwd -P)"
[ "$(otool -l "$R/usr/lib/libSystem.B.dylib" | awk '/rebase_size/{print $2}')" = 0 ] ||
	{ echo "FAIL: libSystem.B.dylib gained rebase info"; exit 5; }
clang -arch arm64 -O2 -Wall -Wextra -Werror "$HERE/mach_m4_spawn.c" -o "$M4/mach_m4_spawn"
codesign -s - -f "$M4/mach_m4_spawn" 2>/dev/null
clang -arch arm64 -O2 -Wall -Wextra -Werror -I"$MS" "$HERE/mach_m4_unit.c" \
	"$MO/real/machsrv.o" "$MO/real/xpc_dict.o" "$MO/real/xpc_lookup.o" "$MO/real/proxy.o" -o "$M4/mach_m4_unit"
echo "ok: built machsrv, mach_m4_unit, launch, m4_guest (single dep, rebase_size=0), and mach_m4_spawn at -O2"

echo "== 0. machsrv_serve_many unit tests (invalid args + on_reap ordering)"
bound "$M4/mach_m4_unit" || { echo "FAIL: mach_m4_unit"; exit 4; }

direct_pair() { # BIN MODE TAG OUTPRE
	local bin="$1" mode="$2" tag="$3" pre="$4" rc=0
	GUEST_DARLING_MACH_MSG_MODE="$mode" bound "$bin" --allowlist "$MS/allowlist.txt" \
		--run "$M4/launch" --root "$R" "$M4/dyld" "$R/app/m4_guest" client "darling.m4.$tag" 4d340000 \
		--also "$M4/launch" --root "$R" "$M4/dyld" "$R/app/m4_guest" server "darling.m4.$tag" 1 \
		>"$pre.out" 2>"$pre.err" || rc=$?
	DIRECT_RC="$rc"
	[ "$rc" = 0 ] && want_all "$pre.out" lookup_kr=0 reply_match=1 denied_kr=44e denied_untouched=1 server_served=1 >"$pre.why"
}

echo "== 1. direct sibling rendezvous (raw and fallback modes)"
direct_pair "$MACHSRV" raw direct_raw "$M4/t1_raw" || { echo "FAIL: direct raw $(cat "$M4/t1_raw.why" 2>/dev/null) $(cat "$M4/t1_raw.out" "$M4/t1_raw.err")"; exit 4; }
direct_pair "$MACHSRV" fallback direct_fb "$M4/t1_fb" || { echo "FAIL: direct fallback $(cat "$M4/t1_fb.why" 2>/dev/null) $(cat "$M4/t1_fb.out" "$M4/t1_fb.err")"; exit 4; }
echo "  ok: sibling client/server rendezvous passed in raw and fallback modes"

echo "== 2. posix_spawn inheritance matrix (plain, attr, fork, isolated dummy)"
rc=0
bound45 "$MACHSRV" --allowlist "$MS/allowlist.txt" \
	--run "$M4/mach_m4_spawn" darling.m4.spawn "$M4/launch" "$R" "$M4/dyld" "$R/app/m4_guest" \
	--also "$M4/launch" --root "$R" "$M4/dyld" "$R/app/m4_guest" server darling.m4.spawn 3 \
	>"$M4/t2.out" 2>"$M4/t2.err" || rc=$?
[ "$rc" = 0 ] && want_all "$M4/t2.out" server_served=3 iso_bs_nz=1 iso_svc_nonzero=0 iso_svc_kr=10004003 iso_denied_nonzero=0 iso_denied_kr=10004003 >"$M4/t2.why" &&
	grep -qx 'plain_rc=0x0' "$M4/t2.out" &&
	grep -qx 'attr_rc=0x0' "$M4/t2.out" &&
	grep -qx 'fork_rc=0x0' "$M4/t2.out" &&
	grep -qx 'isolated_rc=0x0' "$M4/t2.out" &&
	[ "$(grep -cx 'reply_match=0x0000000000000001' "$M4/t2.out")" = 3 ] &&
	[ "$(grep -cx 'denied_kr=0x000000000000044e' "$M4/t2.out")" = 3 ] ||
	{ echo "FAIL: t2 rc=$rc $(cat "$M4/t2.why" 2>/dev/null)"; cat "$M4/t2.out" "$M4/t2.err"; exit 4; }
echo "  ok: plain, attr, fork all reached sibling (3/3), denied=0x44e; isolated dummy failed both lookups"

sigterm_both() { # BIN SIG EXPECT_RC: start two sleep children, send SIG, require EXPECT_RC and BOTH dead; rc 1 = survived/wrong rc, rc 2 = spawn failure
	local bin="$1" sig="${2:-TERM}" expect="${3:-143}" ms="" c1="" c2="" cpids="" st_rc=0 i c1a=0 c2a=0
	"$bin" --allowlist "$MS/allowlist.txt" --run /bin/sleep 20 --also /bin/sleep 20 >"$M4/sig.out" 2>"$M4/sig.err" & ms=$!
	for i in $(seq 1 50); do
		cpids="$(ps -axo pid=,ppid= | awk -v p="$ms" '$2 == p { print $1 }')"
		[ "$(echo "$cpids" | grep -c '[0-9]' || true)" = 2 ] && break
		sleep 0.1
	done
	c1="$(echo "$cpids" | sed -n '1p')"; c2="$(echo "$cpids" | sed -n '2p')"
	if [ -z "$c1" ] || [ -z "$c2" ]; then
		for p in $cpids "$ms"; do kill -9 "$p" 2>/dev/null || true; done
		wait "$ms" 2>/dev/null || true
		return 2
	fi
	kill "-$sig" "$ms"
	if wait_gone "$ms" 25; then
		wait "$ms" || st_rc=$?
	else
		alive "$c1" && c1a=1; alive "$c2" && c2a=1
		SIG_WHY="machsrv_alive=1 c1_alive=$c1a c2_alive=$c2a"
		kill -9 "$ms" 2>/dev/null || true
		[ "$c1a" = 1 ] && kill -9 "$c1" 2>/dev/null || true
		[ "$c2a" = 1 ] && kill -9 "$c2" 2>/dev/null || true
		wait "$ms" 2>/dev/null || true
		return 1
	fi
	alive "$c1" && c1a=1; alive "$c2" && c2a=1
	if [ "$st_rc" = "$expect" ] && [ "$c1a" = 0 ] && [ "$c2a" = 0 ]; then
		return 0
	fi
	SIG_WHY="st_rc=$st_rc c1_alive=$c1a c2_alive=$c2a"
	[ "$c1a" = 1 ] && { kill -9 "$c1" 2>/dev/null || true; wait_gone "$c1" 10 || true; }
	[ "$c2a" = 1 ] && { kill -9 "$c2" 2>/dev/null || true; wait_gone "$c2" 10 || true; }
	return 1
}

echo "== 3. multi-child SIGTERM/SIGINT forwarding, CLI bounds, partial spawn drain"
SIG_WHY=""
sigterm_both "$MACHSRV" TERM 143 || { echo "FAIL: SIGTERM did not terminate both sleep children ($SIG_WHY)"; exit 4; }
echo "  ok: SIGTERM exited 143 and terminated both children"
SIG_WHY=""
sigterm_both "$MACHSRV" INT 130 || { echo "FAIL: SIGINT did not terminate both sleep children ($SIG_WHY)"; exit 4; }
echo "  ok: SIGINT exited 130 and terminated both children"

expect_rc() { local want="$1" label="$2" got=0; shift 2; bound "$MACHSRV" "$@" >"$M4/cli.out" 2>"$M4/cli.err" || got=$?; [ "$got" = "$want" ] || { echo "FAIL: $label got rc=$got want $want ($(cat "$M4/cli.err"))"; exit 4; }; }
expect_rc 2 "leading --also" --run --also /usr/bin/true
expect_rc 2 "trailing --also" --run /usr/bin/true --also
expect_rc 2 "consecutive --also" --run /usr/bin/true --also --also /usr/bin/true
expect_rc 2 "empty string cmd" --run ""
expect_rc 2 "empty string --also cmd" --run /usr/bin/true --also ""
args16=(--run /usr/bin/true); for i in $(seq 2 16); do args16+=(--also /usr/bin/true); done
expect_rc 0 "16 commands" "${args16[@]}"
expect_rc 2 "17 commands" "${args16[@]}" --also /usr/bin/true
pt0="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
expect_rc 3 "partial spawn drain" --run /bin/sleep 20.4 --also /nonexistent_m4_cmd
pt1="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
perl -e 'exit(($ARGV[1] - $ARGV[0] < 5.0) ? 0 : 1)' "$pt0" "$pt1" || { echo "FAIL: partial spawn drain took too long"; exit 4; }
[ -z "$(ps -axo command= | grep -F '/bin/sleep 20.4' | grep -v grep || true)" ] || { echo "FAIL: partial spawn leaked /bin/sleep 20.4"; exit 4; }
echo "  ok: empty/\"\"/16/17 CLI bounds and partial spawn drain passed"

"$MACHSRV" --allowlist "$MS/allowlist.txt" --run /bin/sleep 20.5 --also /usr/bin/true >"$M4/early.out" 2>"$M4/early.err" & ems=$!
PIDS="$PIDS $ems"
ec1=""
for i in $(seq 1 30); do
	ecp="$(ps -axo pid=,ppid=,command= | awk -v p="$ems" '$2 == p { print $1 " " $3 }')"
	if [ "$(echo "$ecp" | grep -c '[0-9]' || true)" = 1 ] && echo "$ecp" | grep -q 'sleep'; then
		ec1="$(echo "$ecp" | awk '{ print $1 }')"
		PIDS="$PIDS $ec1"
		break
	fi
	sleep 0.1
done
[ -n "$ec1" ] || { echo "FAIL: early-exit child 0 sleep did not start"; exit 4; }
sleep 0.3
ecp="$(ps -axo pid=,ppid=,command= | awk -v p="$ems" '$2 == p { print $1 " " $3 }')"
[ "$(echo "$ecp" | grep -c '[0-9]' || true)" = 1 ] && echo "$ecp" | grep -q "^$ec1 " || { echo "FAIL: unexpected children before early-exit SIGTERM: $ecp"; exit 4; }
kill -TERM "$ems"
erc=0; wait_gone "$ems" 25 && { wait "$ems" || erc=$?; } || { echo "FAIL: early-exit machsrv hung"; exit 4; }
[ "$erc" = 143 ] && ! alive "$ec1" || { echo "FAIL: early-exit SIGTERM erc=$erc ec1_alive=$(alive "$ec1" && echo 1 || echo 0)"; exit 4; }
PIDS=""
echo "  ok: early-exit child reap + SIGTERM exited 143 and killed child 0"

echo "== 4. mutation probes"
mut_ms() { # NAME FILE SED -> sets $MBIN
	local name="$1" file="$2" expr="$3" d="$M4/msrc_$1"
	rm -rf "$d"; cp -R "$MS" "$d"
	sed -i '' -e "$expr" "$d/$file"
	cmp -s "$MS/$file" "$d/$file" && { echo "FAIL: mutation $name changed nothing"; exit 6; }
	"$d/build.sh" "$d" "$d/out" >"$d.build" 2>&1 || { echo "FAIL: mutation $name did not build"; cat "$d.build"; exit 6; }
	MBIN="$d/out/machsrv"
}

mut_ms no_specialport machsrv.c 's/int rc = posix_spawnattr_setspecialport_np(&at, s->service, TASK_BOOTSTRAP_PORT);/int rc = 0; (void)s;/'
# Use lookup-only isolated mode (never sends bootstrap_register to real launchd).
bound "$MACHSRV" --allowlist "$MS/allowlist.txt" --run "$M4/launch" --root "$R" "$M4/dyld" "$R/app/m4_guest" isolated darling.m4.mut_nsp >"$M4/m_nsp_ok.out" 2>"$M4/m_nsp_ok.err"
nsp_rc=0
bound "$MBIN" --allowlist "$MS/allowlist.txt" --run "$M4/launch" --root "$R" "$M4/dyld" "$R/app/m4_guest" isolated darling.m4.mut_nsp >"$M4/m_nsp.out" 2>"$M4/m_nsp.err" || nsp_rc=$?
[ "$nsp_rc" != 0 ] && grep -qx 'iso_denied_nonzero=0x0000000000000001' "$M4/m_nsp.out" || { echo "FAIL: no_specialport survived (rc=$nsp_rc)"; cat "$M4/m_nsp.out" "$M4/m_nsp.err"; exit 6; }
echo "  ok: mutation 'no_specialport' caught (lookup reached real launchd, zero register sent)"

mut_ms no_also_spawn machsrv_main.c 's/for (int k = 0; k < ncmds; k++) {/ncmds = 1; for (int k = 0; k < ncmds; k++) {/'
nas_rc=0; DIRECT_RC=""
direct_pair "$MBIN" raw mut_nas "$M4/m_nas" || nas_rc=$?
[ "$nas_rc" != 0 ] && [ "$DIRECT_RC" = 20 ] && want_all "$M4/m_nas.out" lookup_kr=44e >/dev/null || { echo "FAIL: no_also_spawn unexpected result (nas_rc=$nas_rc direct_rc=$DIRECT_RC)"; cat "$M4/m_nas.out" "$M4/m_nas.err"; exit 6; }
echo "  ok: mutation 'no_also_spawn' caught (exit 20, lookup_kr=0x44e, no wait error)"

mut_ms serve_only_first machsrv.c 's/while (remaining > 0) {/while (remaining > 0 \&\& !done[0]) {/'
t0="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
bound "$MACHSRV" --allowlist "$MS/allowlist.txt" --run /usr/bin/true --also /bin/sleep 2 >"$M4/m_sof_ok.out" 2>"$M4/m_sof_ok.err"
t1="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
perl -e 'exit(($ARGV[1] - $ARGV[0] >= 1.8) ? 0 : 1)' "$t0" "$t1" || { echo "FAIL: unmutated machsrv returned before sibling finished"; exit 6; }
t0="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
bound "$MBIN" --allowlist "$MS/allowlist.txt" --run /usr/bin/true --also /bin/sleep 2 >"$M4/m_sof.out" 2>"$M4/m_sof.err"
t1="$(perl -MTime::HiRes=time -e 'printf "%.2f", time')"
perl -e 'exit(($ARGV[1] - $ARGV[0] < 1.5) ? 0 : 1)' "$t0" "$t1" || { echo "FAIL: serve_only_first did not return early"; exit 6; }
sleep 3.0
echo "  ok: mutation 'serve_only_first' caught (unmutated waited >= 1.8s, mutated exited < 1.5s)"

mut_ms sigterm_first_only machsrv_main.c 's/for (sig_atomic_t k = 0; k < n; k++) {/for (sig_atomic_t k = 0; k < (n > 1 ? 1 : n); k++) {/'
sig_rc=0; SIG_WHY=""
sigterm_both "$MBIN" TERM 143 || sig_rc=$?
[ "$sig_rc" = 1 ] && echo "$SIG_WHY" | grep -Eq 'c[12]_alive=1' || { echo "FAIL: sigterm_first_only not caught for surviving child (rc=$sig_rc, $SIG_WHY)"; exit 6; }
echo "  ok: mutation 'sigterm_first_only' caught ($SIG_WHY)"

m4_strays="$(ps -axo pid=,command= | grep -F "$M4/" | grep -v grep || true)"
[ -z "$m4_strays" ] || { echo "FAIL: M4 stray processes: $m4_strays"; exit 3; }
mach_no_strays
echo "mach_m4 OK"

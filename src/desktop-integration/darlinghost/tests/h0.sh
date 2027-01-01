#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# H0 proof: provider wire tests, dh-run, host-side client cases (both hosts) and native arm64 guest cases (arm64 host only).
# Usage: h0.sh [--host arm64|x86_64] [--quick] [--asan]   --quick: stress batches of 100 instead of 1000; --asan: host tools under ASan
# Prints one line per case (ok, or FAIL name: got, want), keeps going after a failure, and exits 1 if any case failed or the number of
# cases run is not the expected one. A missing prerequisite is a FAIL naming the variable to set.
#   DH_TEST_DYLD       the prebuilt dyld (default build-macos/dyld/out/dyld)
#   DH_TEST_LIBSYSTEM  the private libSystem.B.dylib (default build-macos/libsystem/libSystem.B.dylib)
# Each run builds into a fresh build-macos/darlinghost/run-* directory; old ones are left alone.
set -uo pipefail
EXPECT_COMMON=219 # provider 97, dh-run 20, bootstrap 65, host-side 37; the native guest section adds the rest: 282 cases run with the log queue (279 and the 3 audio rows with good arguments, by reading), 276 without it
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"; LS="$MLDR/libsystem"; MS="$MLDR/machsrv"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; BATCH=1000; SAN=()
usage() { echo "usage: h0.sh [--host arm64|x86_64] [--quick] [--asan]" >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--quick) BATCH=100 ;;
	--asan) SAN=(-fsanitize=address -g) ;;
	*) usage ;;
	esac
	shift
done
RUN="$REPO/build-macos/darlinghost/run-$(date +%Y%m%d-%H%M%S)-$$-$ARCH"
mkdir -p "$REPO/build-macos/darlinghost" && mkdir "$RUN" && mkdir "$RUN/bin" || { echo "FAIL cannot create $RUN" >&2; exit 2; }
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0; n=0; bad=0
check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=$((bad + 1)); fi; }
fail() { echo "FAIL $1"; bad=$((bad + 1)); }
# startb SECS OUT CMD...: CMD in its own process group with stdout in OUT (never a pipe, so no orphan can hold anything open). On the timeout, or on
# TERM/INT/HUP to the wrapper, the group gets TERM, then KILL after 20 s (dh-run may be in a 10 s lookup and needs up to 6 for its own teardown). LASTB is the wrapper's pid, which is also what the trap below stops.
PIDS=(); LASTB=
startb() {
	perl -e 'use POSIX ":sys_wait_h"; my ($t, $out) = (shift, shift); my ($p, $early);
		sub stop { my $rc = shift; if (!$p) { $early = $rc; return } # before the fork is done: remembered, acted on below
			kill "TERM", -$p; my $d = time + 20; while (time < $d && !waitpid($p, WNOHANG)) { select(undef, undef, undef, 0.1) } kill "KILL", -$p; waitpid($p, 0); exit $rc }
		$SIG{$_} = sub { stop(143) } for qw(TERM INT HUP); $SIG{ALRM} = sub { stop(124) };
		my $f = fork; defined $f or exit 125;
		if (!$f) { $SIG{$_} = "DEFAULT" for qw(TERM INT HUP ALRM); exit 143 if $early; setpgrp(0, 0); open STDIN, "</dev/null"; open STDOUT, ">", $out or exit 126; exec @ARGV; exit 127 }
		setpgrp($f, 0); $p = $f; stop($early) if $early;
		alarm $t; waitpid($p, 0); my $s = $?; alarm 0; kill "KILL", -$p; # whatever the command left in its group
		exit(($s & 127) ? 128 + ($s & 127) : $s >> 8)' "$@" &
	LASTB=$!; PIDS+=($LASTB)
}
endb() { local x r=(); wait "$1"; local rc=$?; for x in ${PIDS[@]+"${PIDS[@]}"}; do [ "$x" = "$1" ] || r+=("$x"); done; PIDS=(${r[@]+"${r[@]}"}); return $rc; }
bound() { startb "$@"; endb $LASTB; }
cleanup() { local p i alive; trap - EXIT INT TERM HUP; for p in ${PIDS[@]+"${PIDS[@]}"}; do kill -TERM "$p" 2> /dev/null; done
	for i in $(seq 250); do alive=0; for p in ${PIDS[@]+"${PIDS[@]}"}; do kill -0 "$p" 2> /dev/null && alive=1; done; [ $alive = 0 ] && break; sleep 0.1; done
	for p in ${PIDS[@]+"${PIDS[@]}"}; do kill -KILL "$p" 2> /dev/null; done; }
trap cleanup EXIT; trap 'cleanup; exit 143' TERM; trap 'cleanup; exit 130' INT; trap 'cleanup; exit 129' HUP
relay() { # relays a test program's case lines, counting them; $1: its name, $2: its exit status, stdin: its output
	local l seen=0; while IFS= read -r l; do case "$l" in "ok   "*) n=$((n + 1)); echo "$l" ;; "FAIL "*) n=$((n + 1)); bad=$((bad + 1)); seen=1; echo "$l" ;; "  "*) echo "$l" ;; esac; done
	[ "$2" -eq 0 ] || [ $seen -eq 1 ] || fail "$1: exit status $2"
}
build() { local name=$1; shift; "$@" > "$RUN/build-$name.log" 2>&1 || { fail "build $name (see $RUN/build-$name.log)"; return 1; }; }
echo "== h0.sh host=$ARCH batch=$BATCH asan=${SAN[*]:-no} run=$RUN"
CF=(-arch "$ARCH" -O1 -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$D/include" -I"$D/provider" -I"$MS") # the test programs are not sanitized: ASan slows their log scans 20-fold
MSRC=("$MS/machsrv.c" "$MS/xpc_lookup.c" "$MS/xpc_dict.c" "$MS/proxy.c")
B="$RUN/bin"
build host "$D/tools/build_host.sh" "$ARCH" "$B" ${SAN[@]+"${SAN[@]}"} || exit 1
build provider-test clang "${CF[@]}" "$D/tests/h0_provider_test.c" "$D/provider/dh_bootstrap_raw.c" "${MSRC[@]}" -o "$B/h0_provider_test"
build boot-probe clang "${CF[@]}" "$D/tests/h0_boot_probe.c" -o "$B/h0_boot_probe"
build env-provider clang "${CF[@]}" "$D/tests/h0_env_provider.c" -o "$B/h0_env_provider"
build boot-client clang "${CF[@]}" -I"$D/provider" "$D/tests/h0_boot_client.c" "$D/provider/dh_bootstrap_raw.c" -o "$B/h0_boot_client"
build once clang "${CF[@]}" -I"$D/provider" "$D/tests/h0_once_provider.c" "$D/provider/dh_bootstrap_raw.c" -o "$B/h0_once_provider"
build fake clang "${CF[@]}" "$D/tests/h0_fake_provider.c" "$D/provider/dh_bootstrap_raw.c" -o "$B/h0_fake_provider"
build hostlib "$D/tools/build_client.sh" host "$ARCH" "$RUN/hostlib" -DDH_TEST_COUNTERS ${SAN[@]+"${SAN[@]}"} &&
	build host-client clang "${CF[@]}" ${SAN[@]+"${SAN[@]}"} "$D/tests/h0_host_client.c" "$RUN/hostlib/libdarlinghost_host.a" "${MSRC[@]}" -o "$B/h0_host_client"
# a test provider with the region kind, for the native guest's region case (its own build: the shipped provider has no test kind)
build provider-rk-o clang -arch "$ARCH" -O1 -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$D/include" -I"$D/provider" -I"$D/tests" -I"$MS" -DDH_TEST_KIND -Dmach_msg=dh_test_mach_msg -c "$D/provider/dh_provider.c" -o "$B/provider-rk.o"
build provider-rk clang -arch "$ARCH" -O1 -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$D/include" -I"$D/provider" -I"$D/tests" -I"$MS" "$B/provider-rk.o" "$D/provider/dh_bootstrap_raw.c" "$D/tests/test_kind.c" "$D/tests/region_kind.c" "$D/provider/dh_region.c" -o "$B/dh-provider-rk"
# a provider whose API major is 2, for the version cases: its own copy of the headers comes first on the include path
mkdir "$RUN/v2inc" && cp "$D"/include/*.h "$RUN/v2inc/" && sed -i '' 's/((0u << 16) | 1u)/((2u << 16) | 1u)/' "$RUN/v2inc/darlinghost.h" &&
	build v2 clang -arch "$ARCH" -O2 -I"$RUN/v2inc" -I"$D/include" -I"$D/provider" ${SAN[@]+"${SAN[@]}"} "$D/provider/dh_provider.c" "$D/provider/dh_bootstrap_raw.c" -o "$B/dh-provider-v2"

echo "== provider wire tests"
for m in main test test2 v2; do
	prov=$B/dh-provider; [ $m = v2 ] && prov=$B/dh-provider-v2
	bound 900 "$RUN/out-provider-$m" "$B/h0_provider_test" "$prov" "$RUN/provider-$m.log" $m $BATCH; rc=$?; relay "provider-test $m" $rc < "$RUN/out-provider-$m"
done

. "$D/tests/h0_bootstrap.sh"
echo "== dh-run"
DR=("$B/dh-run" --provider "$B/dh-provider"); E=/usr/bin/env; ln -s /bin/sleep "$RUN/sleeper" # processes are found by paths under $RUN, never by machine-wide patterns
run_dr() { local k=$1; shift; bound 60 "$RUN/out-$k" "$B/dh-run" "$@" 2> "$RUN/err-$k"; }
pvof() { sed -n 's/^dh-run: provider pid=[0-9]* pidversion=//p' "$RUN/err-$1"; }
npids() { pgrep -f "$1" | wc -l | tr -d ' '; }
DH_PROVIDER_PIDVERSION=1 GUEST_DH_PROVIDER_PIDVERSION=2 DH_PROVIDER_SERVICE=x DH_PROVIDER_MODE=test GUEST_DH_PROVIDER_MODE=test run_dr env --provider "$B/dh-provider" -- $E; out=$(< "$RUN/out-env")
check "dh-run: the guest gets the provider's pidversion despite DH_PROVIDER_* and GUEST_DH_PROVIDER_* in the parent" "$(grep '^DH_PROVIDER_PIDVERSION=' <<<"$out")" "DH_PROVIDER_PIDVERSION=$(pvof env)"
check "dh-run: a production run leaks no SERVICE, MODE or GUEST_ copy" "$(grep -c 'DH_PROVIDER_SERVICE\|DH_PROVIDER_MODE\|GUEST_DH_PROVIDER' <<<"$out")" 0
run_dr test --test --provider "$B/dh-provider" -- $E
check "dh-run: --test passes SERVICE and MODE" "$(grep -c 'DH_PROVIDER_SERVICE=org.darlinghq.host.test\|DH_PROVIDER_MODE=test' "$RUN/out-test")" 2
run_dr squat --provider "$B/h0_fake_provider" -- "$RUN/sleeper" 5; rc=$?
check "dh-run: a squatter answers PING from another pid, exit status" $rc 5
check "dh-run: the reason is printed" "$(grep -c 'PING reply came from pid' "$RUN/err-squat")" 1
sleep 1; check "dh-run: the squatter processes are gone" "$(npids "$B/h0_fake_provider")" 0
printf '#!/bin/sh\ntouch %s/neverin-started\nexec %s 60\n' "$RUN" "$RUN/sleeper" > "$RUN/neverin.sh"; printf '#!/bin/sh\ntouch %s/guest-started\n' "$RUN" > "$RUN/guest.sh"
printf '#!/bin/sh\necho "driver started pid=$$ svc=$DH_PROVIDER_SERVICE mode=$DH_PROVIDER_MODE pv=$DH_PROVIDER_PIDVERSION" >&2\n%s 4242 &\ntouch "$0.ran"\n' "$RUN/sleeper" > "$RUN/drv.sh"; chmod +x "$RUN"/*.sh
startb 60 "$RUN/out-term" "$B/dh-run" --provider "$RUN/neverin.sh" -- "$RUN/guest.sh" 2> "$RUN/err-term"; dp=$LASTB
for _ in $(seq 100); do [ -e "$RUN/neverin-started" ] && break; sleep 0.1; done
kill -TERM "$(pgrep -f "^$B/dh-run --provider $RUN/neverin.sh" | head -1)"; endb $dp; rc=$?
check "dh-run: SIGTERM during check-in, exit status" $rc 143
check "dh-run: no guest was started" "$([ -e "$RUN/guest-started" ] && echo started || echo none)" none
sleep 1; check "dh-run: the provider that never checked in is gone" "$(npids "$RUN/sleeper 60")" 0
startb 60 "$RUN/out-kill" "$B/dh-run" --provider "$B/dh-provider" -- "$RUN/sleeper" 30 2> "$RUN/err-kill"; dp=$LASTB
for _ in $(seq 100); do pp=$(sed -n 's/^dh-run: provider pid=\([0-9]*\) .*/\1/p' "$RUN/err-kill"); [ -n "$pp" ] && break; sleep 0.1; done
kill -KILL "$pp"; endb $dp; check "dh-run: the provider killed mid-run, exit status" $? 6
run_dr drv --test --driver "$RUN/drv.sh" -- --provider "$B/dh-provider" -- /bin/sh -c "n=0; while [ ! -e $RUN/drv.sh.ran ] && [ \$n -lt 100 ]; do $RUN/sleeper 0.2; n=\$((n + 1)); done"
npid=$(sed -n 's/.*test driver named pid=\([0-9]*\)$/\1/p' "$RUN/err-drv" | head -1); sline=$(grep 'driver started' "$RUN/err-drv" | head -1)
n1=$(grep -n 'test driver named' "$RUN/err-drv" | head -1); n2=$(grep -n 'driver started' "$RUN/err-drv" | head -1)
check "dh-run: the driver is named before it runs" "$([ "${n1%%:*}" -lt "${n2%%:*}" ] 2> /dev/null && echo yes)" yes
check "dh-run: the name is the driver's pid" "$npid" "$(sed -n 's/.*driver started pid=\([0-9]*\) .*/\1/p' <<<"$sline")"
check "dh-run: the driver sees the service, mode and pidversion" "${sline#*svc=}" "org.darlinghq.host.test mode=test pv=$(pvof drv)"
check "dh-run: the driver's background child is gone after teardown" "$(npids "$RUN/sleeper 4242")" 0
for u in "" "--driver true -- --provider P -- true" "--bogus" "-- true" "--test-mem-cap 100 --provider P -- true" "--provider P --"; do
	bound 30 /dev/null "$B/dh-run" ${u//P/$B/dh-provider} 2> /dev/null; check "dh-run: bad usage exits 2 (\"$u\")" $? 2
done
echo "== host bootstrap"
bootstrap_cases
echo "== host-side client (DH_HOST_SIDE build)"
for c in resolve resolve-nopv resolve-big resolve-x resolve-noname died rights pingfull mode stall; do
	H0_LOG="$RUN/host-$c.log" bound 150 "$RUN/out-host-$c" "$B/h0_host_client" "$B/dh-provider" $c 2> "$RUN/host-$c.log"; rc=$?; relay "host-client $c" $rc < "$RUN/out-host-$c"
done
echo "== native arm64 guest"
# The guests need the dh-run and the provider of this run around them, so they cannot use a common start script that brings its own or none.
mkdir -p "$RUN/guest-home" "$RUN/guest-tmp"; export HOME="$RUN/guest-home" CFFIXED_USER_HOME="$RUN/guest-home" TMPDIR="$RUN/guest-tmp" # a guest works in folders of the run, never in the real home
case "$ARCH" in
arm64)
	DYLD="${DH_TEST_DYLD:-$REPO/build-macos/dyld/out/dyld}"; LSDYLIB="${DH_TEST_LIBSYSTEM:-$REPO/build-macos/libsystem/libSystem.B.dylib}"
	[ -x "$DYLD" ] || fail "DH_TEST_DYLD: no dyld at $DYLD, set DH_TEST_DYLD"
	[ -f "$LSDYLIB" ] || fail "DH_TEST_LIBSYSTEM: no libSystem.B.dylib at $LSDYLIB, set DH_TEST_LIBSYSTEM"
	if [ -x "$DYLD" ] && [ -f "$LSDYLIB" ] && build guestlib "$D/tools/build_client.sh" guest "$RUN/guestlib" "$D/tests/region_kind_client.c"; then
		SDK="$(xcrun --sdk macosx --show-sdk-path)"; RES="$(clang -print-resource-dir)/include"; R="$RUN/root"; mkdir -p "$R/usr/lib" "$R/app"
		cp "$LSDYLIB" "$R/usr/lib/libSystem.B.dylib"; cp "$RUN/guestlib/libdarlinghost.dylib" "$R/usr/lib/"; cp "$DYLD" "$RUN/dyld"; codesign -s - -f "$RUN/dyld" 2> /dev/null
		LCF=(-arch "$ARCH" -O2 -Wall -Wextra -Werror -fno-stack-protector -ffreestanding -fno-builtin -I"$MLDR" -I"$MLDR/..")
		ok=1; for f in macho_map gmem; do clang "${LCF[@]}" -c "$MLDR/$f.c" -o "$RUN/$f.o" || ok=0; done
		clang "${LCF[@]}" -c "$MLDR/dyld-port/launch.c" -o "$RUN/launch.o" || ok=0
		clang -arch "$ARCH" -nostdlib -Wl,-e,_start -L"$SDK/usr/lib" -lSystem "$RUN"/{macho_map,gmem,launch}.o -o "$RUN/launch" && codesign -s - -f "$RUN/launch" 2> /dev/null || ok=0
		for c in 1 2 3 4 6 7; do
			clang -arch arm64 -mmacosx-version-min=11.0 -O2 -DCASE=$c -Wall -Wextra -Wno-unused -Werror -fno-stack-protector -ffreestanding -fno-builtin -nostdinc -isystem "$LS/libc/include" -isystem "$RES" -I"$D/include" -I"$D/tests" -c "$D/tests/h0_guest.c" -o "$RUN/g$c.o" || ok=0 # arch-lint: guest
			clang -arch arm64 -mmacosx-version-min=11.0 -nostdlib -Wl,-e,_main -Wl,-no_fixup_chains -L"$LS" -lSystem -L"$RUN/guestlib" -ldarlinghost "$RUN/g$c.o" -o "$R/app/g$c" && codesign -s - -f "$R/app/g$c" 2> /dev/null || ok=0 # arch-lint: guest
		done
		[ $ok = 1 ] || fail "build guests (launch or the guest programs)"
	fi
	export H0_NCALLS=$(($(grep -c '^int32_t dh_' "$D/include/darlinghost.h") - 2))
	LG=("$RUN/launch" --root "$R" "$RUN/dyld")
	guest() { bound 90 "$RUN/out-guest" "$@" 2>> "$RUN/guest.log"; relay "guest" $? < "$RUN/out-guest"; }
	gen() { local name=$1 want=$2 flags=$3 mode=$4; shift 4; H0_NAME="$name" H0_WANT=$want H0_FLAGS=$flags H0_MODE=$mode guest "$@" "${LG[@]}" "$R/app/g2"; }
	guest "${DR[@]}" -- "${LG[@]}" "$R/app/g1"
	guest "${DR[@]}" -- "${LG[@]}" "$R/app/g3"
	gen "no DH_PROVIDER_PIDVERSION" -9 0 "" "${DR[@]}" -- $E -u DH_PROVIDER_PIDVERSION
	gen "garbage DH_PROVIDER_PIDVERSION" -9 0 "" "${DR[@]}" -- $E DH_PROVIDER_PIDVERSION=abc
	gen "DH_PROVIDER_PIDVERSION of another process" -9 0 "" "${DR[@]}" -- $E DH_PROVIDER_PIDVERSION=4294967295
	gen "real DH_PROVIDER_PIDVERSION plus 2^32" -9 0 "" "${DR[@]}" -- /bin/sh -c 'DH_PROVIDER_PIDVERSION=$((DH_PROVIDER_PIDVERSION + 4294967296)); export DH_PROVIDER_PIDVERSION; exec "$@"' sh
	gen "real DH_PROVIDER_PIDVERSION followed by x" -9 0 "" "${DR[@]}" -- /bin/sh -c 'DH_PROVIDER_PIDVERSION=${DH_PROVIDER_PIDVERSION}x; export DH_PROVIDER_PIDVERSION; exec "$@"' sh
	gen "offscreen provider, flags 0 refused" -9 0 "" "${DR[@]}" --offscreen -- 
	gen "offscreen provider, DH_OFFSCREEN accepted" 0 1 2 "${DR[@]}" --offscreen --
	gen "test provider reached through SERVICE and MODE" 0 0 3 "${DR[@]}" --test --
	gen "test provider not reached by a production lookup" -9 0 "" "${DR[@]}" --test -- $E -u DH_PROVIDER_MODE
	gen "DH_TEST to a production provider refused" -1 2 "" "${DR[@]}" --
	gen "DH_TEST from a process that is not the driver refused" -1 2 "" "${DR[@]}" --test --
	H0_NAME="DH_TEST from the named driver accepted" H0_WANT=0 H0_FLAGS=2 guest "$B/dh-run" --test --driver "${LG[@]}" "$R/app/g2" -- --provider "$B/dh-provider" -- /bin/sh -c "while pgrep -f '$R/[a]pp/g2' > /dev/null; do $RUN/sleeper 0.2; done" # the guest outlives the driver, a process of its own
	for c in 4 6; do guest "$B/h0_host_client" "$B/dh-provider" guest "${LG[@]}" "$R/app/g$c"; done
	guest "$B/dh-run" --provider "$B/dh-provider-rk" --test -- "${LG[@]}" "$R/app/g7" # the test provider with the region kind
	H0_NAME="no provider running" H0_WANT=-9 H0_FLAGS=0 guest "$B/h0_host_client" "$B/dh-provider" guest-noprov "${LG[@]}" "$R/app/g2"
	;;
*) echo "n/a on $ARCH: native arm64 guests need an arm64 host (no emulated arm64 core yet)" ;;
esac
if [ ${#SAN[@]} -gt 0 ]; then check "asan: no report in any provider, dh-run, host-client or guest log" "$(cat "$RUN"/provider-*.log "$RUN"/err-* "$RUN"/host-*.log "$RUN"/guest.log 2> /dev/null | grep -c AddressSanitizer)" 0; fi
case "$ARCH" in arm64) want=$((EXPECT_COMMON + 63)) ;; *) want=$EXPECT_COMMON ;; esac
[ ${#SAN[@]} -gt 0 ] && want=$((want + 1))
echo "== $n cases run (expected $want), $bad failed"
[ "$n" -eq "$want" ] || { echo "FAIL case count: ran $n, expected $want"; bad=$((bad + 1)); }
[ "$bad" -eq 0 ]

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Channel layer proof: channel_test.c against a provider with the test-only channel kinds, and a check that the shipped provider has none.
# Usage: channel.sh [--host arm64|x86_64] [--asan | --tsan] [--quick] [--only "MODE..."]   modes: core caps mem call plain offscreen last disc find proc procq stall stalldead stallclose; --quick: 10 repetitions, not 20
# One line per case; exits 1 if a case failed or, without --only, if the number of cases is not the expected one.
set -uo pipefail
EXPECT=457 # 363 + 94 of the stall modes (30, 21 and 43): set by reading, not run
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"; MS="$MLDR/machsrv"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); ROUNDS=20; MODES="core caps mem call plain offscreen last disc find proc procq stall stalldead stallclose"; ONLY=; ORPHAN=
usage() { echo 'usage: channel.sh [--host arm64|x86_64] [--asan | --tsan] [--quick] [--only "MODE..."]' >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--asan) SAN=(-fsanitize=address) ;;
	--tsan) SAN=(-fsanitize=thread) ;;
	--quick) ROUNDS=10 ;;
	--only) shift; [ -n "${1:-}" ] || usage; MODES=$1; ONLY=1; case " $MODES " in *" orphan "*) ORPHAN=1; MODES=${MODES//orphan/} ;; esac ;;
	*) usage ;;
	esac
	shift
done
RUN="$REPO/build-macos/darlinghost/chan-$(date +%Y%m%d-%H%M%S)-$$-$ARCH"
mkdir -p "$REPO/build-macos/darlinghost" && mkdir "$RUN" || { echo "FAIL cannot create $RUN" >&2; exit 2; }
# symbolize=0: under the test's private bootstrap server the sanitizer's symbolizer never starts, and the provider would hang in its first report
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0; n=0; bad=0
check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=$((bad + 1)); fi; }
# startb SECS OUT CMD...: CMD in its own process group with stdout in OUT (never a pipe, so no orphan can hold anything open). On the timeout, or on
# TERM/INT/HUP to the wrapper, the group gets TERM, then KILL after 20 s (channel_test ends its provider on TERM). LASTB is the wrapper's pid, which is also what the trap below stops.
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
build() { local name=$1; shift; "$@" > "$RUN/build-$name.log" 2>&1 || { echo "FAIL build $name (see $RUN/build-$name.log)"; exit 1; }; }
echo "== channel.sh host=$ARCH rounds=$ROUNDS ${SAN[*]:-no sanitizer} run=$RUN"
W=(-arch "$ARCH" -g -Wall -Wextra -Wno-unused-parameter -Werror -I"$D/include" -I"$D/provider" -I"$D/tests" -I"$MS")
CF=("${W[@]}" -O2 ${SAN[@]+"${SAN[@]}"})
build shipped "$D/tools/build_host.sh" "$ARCH" "$RUN/ship"
build hostlib "$D/tools/build_client.sh" host "$ARCH" "$RUN/hostlib" -DDH_TEST_COUNTERS ${SAN[@]+"${SAN[@]}"}
build provider clang "${CF[@]}" -DDH_TEST_KIND -Dmach_msg=dh_test_mach_msg -c "$D/provider/dh_provider.c" -o "$RUN/provider.o"
build test-provider clang "${CF[@]}" "$RUN/provider.o" "$D/provider/dh_bootstrap_raw.c" "$D/tests/test_kind.c" "$D/tests/region_kind.c" "$D/provider/dh_region.c" -o "$RUN/dh-provider-test"
build last-provider clang "${CF[@]}" -DDH_TEST_KIND -Dmach_msg=dh_test_mach_msg -DDH_FIRST_HANDLE=0xfffffffdu -DDH_FIRST_CONN_ID=0xfffffffdu -c "$D/provider/dh_provider.c" -o "$RUN/last.o"
build last-test-provider clang "${CF[@]}" "$RUN/last.o" "$D/provider/dh_bootstrap_raw.c" "$D/tests/test_kind.c" "$D/tests/region_kind.c" "$D/provider/dh_region.c" -o "$RUN/dh-provider-last"
build channel-test clang "${W[@]}" -O1 ${SAN[@]+"${SAN[@]}"} "$D/tests/channel_test.c" "$RUN/hostlib/libdarlinghost_host.a" "$MS"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -o "$RUN/channel_test"

# The number of symbols of the test kinds, or why it is not known: nm must work and show a function every provider has.
kindsyms() { nm "$1" > "$RUN/nm.txt" 2>&1 || { echo "nm failed"; return; }; grep -q ' T _dh_send_reply$' "$RUN/nm.txt" || { echo "no symbols"; return; }; grep -c '_dh_test_\|_tk_' "$RUN/nm.txt"; }
check "the test build has the test kinds" "$([ "$(kindsyms "$RUN/dh-provider-test")" -gt 0 ] 2> /dev/null && echo yes)" yes
check "the shipped dh-provider has no symbol of them" "$(kindsyms "$RUN/ship/dh-provider")" 0
# the options of the limits per process: test only, and never above the total (the channels per process up to 256, the memory up to the provider's total)
for spec in "--test-proc-chans 8" "--test-proc-mem-cap 1024"; do bound 20 /dev/null "$RUN/dh-provider-test" $spec; check "option: $spec without --test is refused" $? 2; done
bound 20 /dev/null "$RUN/ship/dh-provider" --test-proc-chans 8; check "option: the shipped provider refuses --test-proc-chans" $? 2
for spec in "--test-proc-chans 257" "--test-proc-chans 0" "--test-proc-mem-cap 1099511627776" "--test-mem-cap 524288 --test-proc-mem-cap 524289"; do bound 20 /dev/null "$RUN/dh-provider-test" --test $spec; check "option: --test $spec is refused" $? 2; done
for m in $MODES; do
	prov=$RUN/dh-provider-test; [ "$m" = last ] && prov=$RUN/dh-provider-last
	bound 900 "$RUN/out-$m" "$RUN/channel_test" "$prov" "$RUN/$m.log" "$m" $ROUNDS; rc=$?
	echo "== $m"; grep -v '^CASES' "$RUN/out-$m"
	n=$((n + $(grep -c '^ok  \|^FAIL ' "$RUN/out-$m"))); bad=$((bad + $(grep -c '^FAIL ' "$RUN/out-$m")))
	if [ "$(grep -c '^CASES' "$RUN/out-$m")" != 1 ]; then echo "FAIL $m: ended early, status $rc"; bad=$((bad + 1))
	elif [ "$rc" != 0 ] && ! grep -q '^FAIL ' "$RUN/out-$m"; then echo "FAIL $m: every case passed, but the exit status is $rc"; bad=$((bad + 1)); fi
done
if [ -z "$ONLY" ] || [ -n "$ORPHAN" ]; then # the launcher dies while a connection lives: its channels go on, a new CONNECT is refused, the provider ends with the last connection
	# not through bound: its group kill after dh-run ends would take the guest, which is meant to outlive dh-run for a second
	perl -e 'alarm 60; exec @ARGV' "$RUN/ship/dh-run" --provider "$RUN/dh-provider-test" -- "$RUN/channel_test" --orphan org.darlinghq.host > "$RUN/out-orphan" 2> "$RUN/orphan.log"; sleep 3
	check "the launcher killed: the last channel closes and a new one opens on the living connection" "$(grep -c '^orphan: opened=[1-9][0-9]* reopened=[1-9][0-9]* ' "$RUN/out-orphan")" 1
	check "and a new CONNECT gets DH_E_PROVIDER_GONE (-11)" "$(grep -c 'refused=-11 ' "$RUN/out-orphan")" 1
fi
if [ -z "$ONLY" ] || [ -n "$ORPHAN" ]; then # a guest that makes the provider log without end, stderr a pipe nobody reads: another guest's PING still works
	RUN="$RUN" perl -e 'alarm 120; pipe(R, W); $p = fork; if (!$p) { close W; open STDIN, "<&R"; exec "/bin/sleep", "100" } close R; open STDERR, ">&W"; close W; $s = $ENV{RUN}; system("$s/ship/dh-run", "--provider", "$s/dh-provider-test", "--", "/bin/sh", "-c", "$s/channel_test --flood org.darlinghq.host; $s/channel_test --ping org.darlinghq.host"); kill "KILL", $p' > "$RUN/out-flood" 2> /dev/null; sleep 2
	check "a guest that makes the provider log 100000 times: all its calls are answered" "$(grep -c 'flood: answered=100000$' "$RUN/out-flood")" 1
	check "and a second guest's PING still works, stderr a pipe nobody reads" "$(grep -c 'ping: ok$' "$RUN/out-flood")" 1
fi
want=$EXPECT
if [ ${#SAN[@]} -gt 0 ]; then
	reports() { cat "$@" | grep -c 'Sanitizer: '; }
	cat > "$RUN/control.c" <<- 'EOF' # a data race and a read past the end of a block
		#include <pthread.h>
		#include <stdlib.h>
		static int x;
		static void *t(void *a) { x++; return a; }
		int main(int c, char **v) { (void)v; pthread_t h; pthread_create(&h, 0, t, 0); x++; pthread_join(h, 0); volatile char *p = malloc(4); return p[c + 3]; }
	EOF
	build control clang "${CF[@]}" -O0 "$RUN/control.c" -o "$RUN/control"
	bound 60 /dev/null "$RUN/control" 2> "$RUN/control.err"
	check "the sanitizer reports a planted bug" "$([ "$(reports "$RUN/control.err")" -gt 0 ] && echo yes)" yes
	check "no sanitizer report from the provider, the client library or the test" "$(reports "$RUN"/*.log "$RUN"/out-*)" 0; want=$((want + 2))
fi
echo "== $n cases, $bad failed"
[ -n "$ONLY" ] || [ "$n" -eq "$want" ] || { echo "FAIL case count: ran $n, expected $want"; bad=$((bad + 1)); }
[ "$bad" -eq 0 ]

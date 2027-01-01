#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# H1 proof: regions, doorbells and the client's channel table (tests/region_test.c).
# Usage: region.sh [--host arm64|x86_64] [--asan | --tsan] [--only "MODE..."]
# One line per case; exits 1 if a case failed or, without --only, if the number of cases is not the expected one. Builds into a fresh
# build-macos/darlinghost/region-* directory; old ones are left alone.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MODES="region cregion bell table cross kill policy killring fork forkhook forkreg forkfork"; ONLY=
wantof() { case "$1" in region) echo 53 ;; cregion) echo 31 ;; bell) echo 49 ;; table) echo 59 ;; cross) echo 91 ;; kill) echo 10 ;; policy) echo 9 ;; killring) echo 1 ;; fork) echo 22 ;; forkhook) echo 10 ;; forkreg) echo 6 ;; forkfork) echo 2 ;; *) echo 0 ;; esac; } # cases per mode
usage() { echo 'usage: region.sh [--host arm64|x86_64] [--asan | --tsan] [--only "MODE..."]' >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--asan) SAN=(-fsanitize=address) ;;
	--tsan) SAN=(-fsanitize=thread) ;;
	--only) shift; [ -n "${1:-}" ] || usage; MODES=$1; ONLY=1 ;;
	*) usage ;;
	esac
	shift
done
RUN="$REPO/build-macos/darlinghost/region-$(date +%Y%m%d-%H%M%S)-$$-$ARCH"
mkdir -p "$REPO/build-macos/darlinghost" && mkdir "$RUN" || { echo "FAIL cannot create $RUN" >&2; exit 2; }
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0:handle_segv=0:handle_sigbus=0
n=0; bad=0; want=0
# bound SECS OUT CMD...: CMD with stdout and stderr in OUT and a time limit (TERM, then KILL 5 s later). Exit status 142 on the limit.
bound() {
	perl -e 'use Errno; setpgrp(0, 0); my ($t, $o) = (shift, shift); my $late = 0; open STDOUT, ">", $o or exit 126; open STDERR, ">&STDOUT";
		my $k = fork; defined $k or exit 125; if (!$k) { exec @ARGV; exit 127 }
		$SIG{TERM} = "IGNORE"; $SIG{ALRM} = sub { if ($late) { kill "KILL", $k } else { $late = 1; kill "TERM", -$$; alarm 5 } }; alarm $t;
		my $w; do { $w = waitpid($k, 0) } while ($w < 0 && $!{EINTR}); my $s = $?; alarm 0; kill "TERM", -$$;
		exit($w != $k ? 125 : $late ? 142 : ($s & 127) ? 128 + ($s & 127) : $s >> 8)' "$@" &
	wait $! 2> /dev/null
}
echo "== region.sh host=$ARCH ${SAN[*]:-no sanitizer} run=$RUN"
MS="$MLDR/machsrv"
CF=(-arch "$ARCH" -g -O1 -Wall -Wextra -Werror -Wno-unused-parameter -I"$D/include" -I"$D/provider" -I"$D/tests" -I"$MS" ${SAN[@]+"${SAN[@]}"})
build() { local name=$1; shift; bound 300 "$RUN/build-$name.log" "$@" || { echo "FAIL build $name (see $RUN/build-$name.log)"; exit 1; }; }
build hostlib "$D/tools/build_client.sh" host "$ARCH" "$RUN/hostlib" -DDH_TEST_COUNTERS ${SAN[@]+"${SAN[@]}"}
build provider clang "${CF[@]}" -DDH_TEST_KIND -Dmach_msg=dh_test_mach_msg -c "$D/provider/dh_provider.c" -o "$RUN/provider.o"
build test-provider clang "${CF[@]}" "$RUN/provider.o" "$D/provider/dh_bootstrap_raw.c" "$D/tests/test_kind.c" "$D/tests/region_kind.c" "$D/provider/dh_region.c" -o "$RUN/dh-provider-test"
build test clang "${CF[@]}" -DDH_TEST_COUNTERS "$D/tests/region_test.c" "$D/tests/region_kind_client.c" "$D/provider/dh_region.c" "$D/provider/dh_log.c" "$RUN/hostlib/libdarlinghost_host.a" "$MS"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -o "$RUN/region_test"
# the guest form of the library against the private libSystem (every import in its tbd: getpid and sched_yield are there, pthread_atfork is not)
if [ -z "$ONLY" ] || [[ " $MODES " == *" guest "* ]]; then
	echo "== guest"; n=$((n + 1)); want=$((want + 1))
	if bound 300 "$RUN/build-guest.log" "$D/tools/build_client.sh" guest "$RUN/guestlib"; then echo "ok   the guest library builds against the private libSystem"; else echo "FAIL the guest library does not build (see $RUN/build-guest.log)"; bad=$((bad + 1)); fi
fi
MODES=" $MODES "; MODES=${MODES// guest / }
for m in $MODES; do
	bound ${REGION_BOUND:-600} "$RUN/out-$m" "$RUN/region_test" "$m" "$RUN/dh-provider-test" "$RUN/$m-provider.log"; rc=$?
	echo "== $m"; grep -v '^CASES' "$RUN/out-$m"
	c=$(grep -c '^ok  \|^FAIL ' "$RUN/out-$m"); n=$((n + c)); bad=$((bad + $(grep -c '^FAIL ' "$RUN/out-$m"))); want=$((want + $(wantof $m)))
	if [ "$(grep -c '^CASES' "$RUN/out-$m")" != 1 ]; then echo "FAIL $m: ended early, status $rc"; bad=$((bad + 1))
	elif [ "$rc" != 0 ] && ! grep -q '^FAIL ' "$RUN/out-$m"; then echo "FAIL $m: every case passed, but the exit status is $rc (a sanitizer report ends the program with one)"; bad=$((bad + 1)); fi
	[ -n "$ONLY" ] || [ "$c" = "$(wantof $m)" ] || { echo "FAIL $m: ran $c cases, expected $(wantof $m)"; bad=$((bad + 1)); }
done
if [ ${#SAN[@]} -gt 0 ]; then
	# region_test sends its stderr to the provider's log once it has started one, so the reports of both programs are there and not in out-*
	c=$(cat "$RUN"/out-* "$RUN"/*-provider.log 2> /dev/null | grep -c 'Sanitizer: '); n=$((n + 1)); want=$((want + 1))
	if [ "$c" = 0 ]; then echo "ok   no sanitizer report"; else echo "FAIL sanitizer reports: $c lines, in $(cd "$RUN" && grep -l 'Sanitizer: ' out-* ./*-provider.log 2> /dev/null | tr '\n' ' ')"; bad=$((bad + 1)); fi
fi
echo "== $n cases, $bad failed"
[ "$bad" -eq 0 ]

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# H1 proof: regions, doorbells and the client's channel table (tests/region_test.c).
# Usage: region.sh [--host arm64|x86_64] [--asan | --tsan] [--only "MODE..."]
# One line per case; exits 1 if a case failed or, without --only, if the number of cases is not the expected one. Builds into a fresh
# build-macos/darlinghost/region-* directory; old ones are left alone. Full runs go through tasks/lane-suite.sh.
set -uo pipefail
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); MODES="region cregion bell"; ONLY=
wantof() { case "$1" in region) echo 41 ;; cregion) echo 30 ;; bell) echo 38 ;; *) echo 0 ;; esac; } # cases per mode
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
export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0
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
CF=(-arch "$ARCH" -g -O1 -Wall -Wextra -Werror -Wno-unused-parameter -I"$D/include" -I"$D/provider" -I"$D/tests" ${SAN[@]+"${SAN[@]}"})
SRC=("$D/provider/dh_region.c" "$D/client/dh_client_region.c")
bound 300 "$RUN/build.log" clang "${CF[@]}" "$D/tests/region_test.c" "${SRC[@]}" -o "$RUN/region_test" || { echo "FAIL build (see $RUN/build.log)"; exit 1; }
for m in $MODES; do
	bound ${REGION_BOUND:-600} "$RUN/out-$m" "$RUN/region_test" "$m"; rc=$?
	echo "== $m"; grep -v '^CASES' "$RUN/out-$m"
	c=$(grep -c '^ok  \|^FAIL ' "$RUN/out-$m"); n=$((n + c)); bad=$((bad + $(grep -c '^FAIL ' "$RUN/out-$m"))); want=$((want + $(wantof $m)))
	[ "$(grep -c '^CASES' "$RUN/out-$m")" = 1 ] || { echo "FAIL $m: ended early, status $rc"; bad=$((bad + 1)); }
	[ -n "$ONLY" ] || [ "$c" = "$(wantof $m)" ] || { echo "FAIL $m: ran $c cases, expected $(wantof $m)"; bad=$((bad + 1)); }
done
if [ ${#SAN[@]} -gt 0 ]; then
	c=$(cat "$RUN"/out-* | grep -c 'Sanitizer: '); n=$((n + 1)); want=$((want + 1))
	if [ "$c" = 0 ]; then echo "ok   no sanitizer report"; else echo "FAIL sanitizer reports: $c"; bad=$((bad + 1)); fi
fi
echo "== $n cases, $bad failed"
[ "$bad" -eq 0 ]

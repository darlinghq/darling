#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Audio channel proof: audio_channel_test.c against the shipped dh-provider --test (the engine over CoreAudio, offscreen channels). Nothing is played.
# Usage: audio_channel.sh [--host arm64|x86_64] [--asan | --tsan] [--only "MODE..."]   modes: main mem device offscreen kill devkill
# One line per case; exits 1 if a case failed or, without --only, if the number of cases is not the expected one. The device case feeds the
# output device digital silence (DH_AENG_MUTE, offered to a --test provider and a DH_TEST driver only); a host without a device prints SKIP.
set -uo pipefail
want_of() { case "$1" in main) echo 106 ;; mem) echo 7 ;; device) echo 28 ;; devkill) echo 6 ;; killmany) echo $((6 * ${AUDIO_KILLS:-20})) ;; seqlock) echo 16 ;; clocked) echo 19 ;; start) echo 27 ;; startdie) echo 5 ;; devquery) echo 21 ;; devthreads) echo 12 ;; ringhostile) echo 5 ;; offscreen) echo 8 ;; kill) echo 6 ;; *) echo 0 ;; esac; } # cases per mode; a host with no device runs 3 of the 12 device cases
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; MLDR="$REPO/src/startup/mldr/macos"; MS="$MLDR/machsrv"
. "$MLDR/host/host_arch.sh"
ARCH=$HOST_ARCH; SAN=(); PSAN=(); MODES="main mem device offscreen kill devkill clocked seqlock start startdie devquery devthreads ringhostile killmany"; ONLY=
usage() { echo 'usage: audio_channel.sh [--host arm64|x86_64] [--asan | --tsan] [--only "MODE..."]' >&2; exit 2; }
while [ $# -gt 0 ]; do
	case "$1" in
	--host) shift; ARCH=${1:-}; case "$ARCH" in arm64 | x86_64) ;; *) usage ;; esac ;;
	--asan) SAN=(-fsanitize=address); PSAN=("${SAN[@]}") ;;
	--tsan) SAN=(-fsanitize=thread); PSAN=("${SAN[@]}" -include "$(cd "$(dirname "$0")" && pwd)/dh_tsan_provider.h") ;; # the provider too; its region unmap is munmap in this build (dh_tsan_provider.h)
	--only) shift; [ -n "${1:-}" ] || usage; MODES=$1; ONLY=1 ;;
	*) usage ;;
	esac
	shift
done
RUN="$REPO/build-macos/darlinghost/audio-chan-$(date +%Y%m%d-%H%M%S)-$$-$ARCH"
mkdir -p "$REPO/build-macos/darlinghost" && mkdir "$RUN" || { echo "FAIL cannot create $RUN" >&2; exit 2; }
export DHA_CAP_DIR="$RUN"; export ASAN_OPTIONS=detect_leaks=0:symbolize=0 TSAN_OPTIONS=symbolize=0; n=0; bad=0; want=0
# bound SECS OUT CMD...: CMD with stdout and stderr in OUT and a time limit (TERM, then KILL 20 s later). Exit status 142 on the limit.
bound() {
	perl -e 'use Errno; setpgrp(0, 0); my ($t, $o) = (shift, shift); my $late = 0; open STDOUT, ">", $o or exit 126; open STDERR, ">&STDOUT";
		my $k = fork; defined $k or exit 125; if (!$k) { exec @ARGV; exit 127 }
		$SIG{TERM} = "IGNORE"; $SIG{ALRM} = sub { if ($late) { kill "KILL", $k } else { $late = 1; kill "TERM", -$$; alarm 20 } }; alarm $t;
		my $w; do { $w = waitpid($k, 0) } while ($w < 0 && $!{EINTR}); my $s = $?; alarm 0; kill "TERM", -$$;
		exit($w != $k ? 125 : $late ? 142 : ($s & 127) ? 128 + ($s & 127) : $s >> 8)' "$@" &
	wait $! 2> /dev/null
}
echo "== audio_channel.sh host=$ARCH ${SAN[*]:-no sanitizer} run=$RUN"
W=(-I"$D/client" -arch "$ARCH" -g -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Werror -I"$D/include" -I"$D/provider" -I"$D/tests" -I"$MS")
b() { local name=$1; shift; "$@" > "$RUN/build-$name.log" 2>&1 || { echo "FAIL build $name (see $RUN/build-$name.log)"; exit 1; }; }
b provider "$D/tools/build_host.sh" "$ARCH" "$RUN/ship" ${PSAN[@]+"${PSAN[@]}"}
b hostlib "$D/tools/build_client.sh" host "$ARCH" "$RUN/hostlib" -DDHA_TEST_HOOKS -DDH_TEST_COUNTERS ${SAN[@]+"${SAN[@]}"}
b test clang "${W[@]}" -O1 ${SAN[@]+"${SAN[@]}"} "$D/tests/audio_channel_test.c" "$RUN/hostlib/libdarlinghost_host.a" "$MS"/{machsrv,xpc_lookup,xpc_dict,proxy}.c -o "$RUN/audio_channel_test"
# the guest form of the library (private libSystem headers and tbd, every import in the tbd): a host-only call such as pthread_atfork fails here
echo "== guest"; n=$((n + 1)); want=$((want + 1))
if "$D/tools/build_client.sh" guest "$RUN/guestlib" > "$RUN/build-guest.log" 2>&1; then echo "ok   the guest library builds against the private libSystem"; else echo "FAIL the guest library does not build (see $RUN/build-guest.log)"; bad=$((bad + 1)); fi
KILLS=${AUDIO_KILLS:-20}
for m in $MODES; do
	if [ "$m" = killmany ]; then # the kill mode again and again, each time with a fresh provider: a provider that is taken down port by port must never look alive
		: > "$RUN/out-$m"; ends=0; rc=0
		for i in $(seq 1 "$KILLS"); do
			bound ${AUDIO_CHAN_BOUND:-900} "$RUN/out-$m-$i" "$RUN/audio_channel_test" "$RUN/ship/dh-provider" "$RUN/$m-$i.log" kill; r=$?; [ $r = 0 ] || rc=$r
			ends=$((ends + $(grep -c '^CASES' "$RUN/out-$m-$i"))); grep -v '^CASES' "$RUN/out-$m-$i" >> "$RUN/out-$m"
		done
		[ "$ends" = "$KILLS" ] && echo "CASES $ends" >> "$RUN/out-$m"
	else
	bound ${AUDIO_CHAN_BOUND:-900} "$RUN/out-$m" "$RUN/audio_channel_test" "$RUN/ship/dh-provider" "$RUN/$m.log" "$m"; rc=$?
	fi
	echo "== $m"; grep -v '^CASES' "$RUN/out-$m"
	c=$(grep -c '^ok  \|^FAIL \|^WAIT ' "$RUN/out-$m"); sk=$(grep -c '^SKIP' "$RUN/out-$m"); n=$((n + c)); bad=$((bad + $(grep -c '^FAIL ' "$RUN/out-$m")))
	w=$(want_of "$m"); want=$((want + w))
	[ "$(grep -c '^CASES' "$RUN/out-$m")" = 1 ] || { echo "FAIL $m: ended early, status $rc"; bad=$((bad + 1)); }
	[ -n "$ONLY" ] || [ "$sk" -gt 0 ] || [ "$c" = "$w" ] || { echo "FAIL $m: ran $c cases, expected $w"; bad=$((bad + 1)); }
done
if [ ${#SAN[@]} -gt 0 ]; then
	c=$(cat "$RUN"/out-* "$RUN"/*.log | grep -c 'Sanitizer: '); n=$((n + 1)); want=$((want + 1))
	if [ "$c" = 0 ]; then echo "ok   no sanitizer report"; else echo "FAIL sanitizer reports: $c"; bad=$((bad + 1)); fi
fi
nw=$(cat "$RUN"/out-* | grep -c '^WAIT '); echo "== $n cases, $bad failed, $nw waiting"
[ "$nw" -eq 0 ] || { echo "NOT GREEN: $nw cases wait for a fix and did not run"; bad=$((bad + 1)); }
[ "$bad" -eq 0 ]

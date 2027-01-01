#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Ring v1 proof: include/dh_ring.h on arm64, on x86_64 (Rosetta on an arm64 host), under ASan+UBSan and ThreadSanitizer, and
# between an arm64 and an x86_64 program.
# Usage: ring.sh [--only header|arm64|x86_64|cross|asan|tsan]
# Prints one line per case (ok, or FAIL name: got, want), keeps going after a failure, and exits 1 if a case failed or the number of
# cases run is not the expected one. Builds into a fresh build-macos/darlinghost/ring-* directory; old ones are left alone.
set -uo pipefail
FULL=151 HEADER=10 CROSS=4 TSAN=16 # cases per configuration
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; . "$REPO/src/startup/mldr/macos/host/host_arch.sh"
ONLY=
case "${1:-}" in "") ;; --only) ONLY=${2:-}; case "$ONLY" in header | arm64 | x86_64 | cross | asan | tsan) ;; *) ONLY=bad ;; esac ;; *) ONLY=bad ;; esac
[ "$ONLY" != bad ] && [ $# -le 2 ] || { echo "usage: ring.sh [--only header|arm64|x86_64|cross|asan|tsan]" >&2; exit 2; }
can() { arch "-$1" /usr/bin/true 2> /dev/null; } # this host runs programs of architecture $1, natively or under Rosetta
case "$ONLY" in arm64 | x86_64) can "$ONLY" ;; cross) can arm64 && can x86_64 ;; esac || { echo "ring.sh: this $HOST_ARCH host cannot run --only $ONLY" >&2; exit 2; }
mkdir -p "$REPO/build-macos/darlinghost" && RUN=$(mktemp -d "$REPO/build-macos/darlinghost/ring-$(date +%Y%m%d-%H%M%S)-XXXX") || { echo "FAIL cannot create a run directory" >&2; exit 2; }
n=0; bad=0; want=0
check() { n=$((n + 1)); if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: got $2, want $3"; bad=$((bad + 1)); fi; }
fail() { echo "FAIL $1"; bad=$((bad + 1)); }
# bound SECS OUT CMD...: CMD with its output in OUT and a time limit (exit status 142; TERM, then KILL 5 s later). The wrapper leads the process group and stays alive until it
# has ended whatever CMD left in the group, so a group is never signalled after its number could belong to somebody else.
bound() {
	perl -e 'use Errno; setpgrp(0, 0); my ($t, $o) = (shift, shift); my $late = 0; open STDOUT, ">", $o or exit 126; open STDERR, ">&STDOUT";
		my $k = fork; defined $k or exit 125; if (!$k) { exec @ARGV; exit 127 }
		$SIG{TERM} = "IGNORE"; $SIG{ALRM} = sub { if ($late) { kill "KILL", $k } else { $late = 1; kill "TERM", -$$; alarm 5 } }; alarm $t;
		my $w; do { $w = waitpid($k, 0) } while ($w < 0 && $!{EINTR}); my $s = $?; alarm 0; kill "TERM", -$$;
		exit($w != $k ? 125 : $late ? 142 : ($s & 127) ? 128 + ($s & 127) : $s >> 8)' "$@" &
	wait $! 2> /dev/null
}
# The shell's own list of running jobs: nothing to track, so no moment at which a child is unknown and no stale number. The process as well as
# its group, because the wrapper may not have made the group yet.
stop() { local p; trap - INT TERM HUP; for p in $(jobs -rp); do [ "$p" -gt 1 ] && kill -KILL -- "-$p" "$p" 2> /dev/null; done; exit "$1"; }
trap 'stop 130' INT; trap 'stop 143' TERM; trap 'stop 129' HUP
build() { bound 300 "$RUN/build-$1.log" clang -std=c11 -g -Wall -Wextra -Werror -D_DARWIN_C_SOURCE -I"$D/include" "${@:2}" "$D/tests/ring_test.c" -o "$RUN/$1" || { fail "build $1 (see $RUN/build-$1.log)"; return 1; }; }
relay() { # $1: configuration, $2: program (a name in $RUN, or a path), $3...: its arguments; prints its cases with the configuration in front, and counts them
	local cfg=$1 prog=$2 out="$RUN/$1-$(basename "$3").out" l seen=0 rc; case "$prog" in /*) ;; *) prog="$RUN/$prog" ;; esac; bound 400 "$out" "$prog" "${@:3}"; rc=$?
	while IFS= read -r l; do case "$l" in "ok   "*) n=$((n + 1)); echo "ok   $cfg: ${l#ok   }" ;; "FAIL "*) n=$((n + 1)); bad=$((bad + 1)); seen=1; echo "FAIL $cfg: ${l#FAIL }" ;; esac; done < "$out"
	[ $rc -eq 0 ] || [ $seen -eq 1 ] || fail "$cfg: $2 ${*:3}: exit status $rc (see $out)"
}
on() { [ -z "$ONLY" ] || [ "$ONLY" = "$1" ]; }
full() { # $1: configuration, $2...: compiler flags
	want=$((want + FULL)); echo "== $1"
	build "$1" "${@:2}" && relay "$1" "$1" unit hostile guard cache attack threads procs
	build "$1-script" "${@:2}" -DSCRIPT && relay "$1" "$1-script" script
}
echo "== ring.sh host=$HOST_ARCH run=$RUN"
if on header; then
	want=$((want + HEADER)); echo "== header"
	printf '#include "dh_ring.h"\nint32_t a(dh_ring *r, const void *b, uint32_t n, uint32_t *k) { return dh_ring_push(r, b, n, k); }\nint32_t b(dh_ring *r, void *b, uint32_t n, uint32_t *k) { return dh_ring_pop(r, b, n, k); }\nint32_t c(dh_ring *r, const void *b, uint32_t n, uint32_t *k) { return dh_ring_write(r, b, b, n, k); }\nint32_t d(dh_ring *r, void *b, uint32_t *n, uint32_t *k) { return dh_ring_peek(r, b, n, k) + dh_ring_read(r, b, *n); }\nint32_t e(dh_ring *r, dh_slots *s, uint32_t *v, uint32_t *k) { return dh_ring_pop_slot(r, s, v, k) + dh_slots_init(s, 3) + dh_slots_lend(s, 1); }\nint32_t f(dh_ring *r, uint32_t *h, uint32_t *t, void *d) { return dh_ring_init(r, 1, h, t, d, 8, 8) + dh_ring_init_bytes(r, 2, h, t, d, 64, 40); }\n' > "$RUN/use.c"
	for a in arm64 x86_64 i386; do for o in 0 2; do
		bound 60 "$RUN/use-$a-$o.log" clang -arch $a -std=c11 -O$o -ffreestanding -fno-builtin -fno-stack-protector -nostdinc -isystem "$(clang -print-resource-dir)/include" -Wall -Wextra -Wpedantic -Werror -I"$D/include" -c "$RUN/use.c" -o "$RUN/use.o"
		check "header: freestanding $a -O$o needs only" "$? $(nm -u "$RUN/use.o" 2> /dev/null | xargs)" "0 "; rm -f "$RUN/use.o"
	done; done
	for x in objective-c c; do bound 60 "$RUN/use-$x.log" clang -x $x -std=gnu11 -Wall -Wextra -Werror -I"$D/include" -fsyntax-only "$RUN/use.c"; check "header: compiles as $x gnu11" $? 0; done
	relay header "$D/tests/ring_barrier.sh" "$D/include"
fi
if can arm64; then on arm64 && full arm64 -arch arm64 -O2; else echo "n/a on $HOST_ARCH: it cannot run arm64 programs"; fi # arch-lint: guest
on x86_64 && full x86_64 -arch x86_64 -O2
if ! can arm64; then echo "n/a on $HOST_ARCH: the cross-architecture cases need both"; elif on cross; then
	want=$((want + CROSS)); echo "== cross"
	if build cross-arm64 -arch arm64 -O2 && build cross-x86_64 -arch x86_64 -O2; then for f in rec byte; do for pc in arm64:x86_64 x86_64:arm64; do # arch-lint: guest
		p=${pc%:*}; c=${pc#*:}
		head -c 65536 /dev/zero > "$RUN/shared" # both programs map this file
		bound 90 "$RUN/cross-$p-$f.out" /bin/bash -c '"$1" cross "$3" p "$4" & "$2" cross "$3" c "$4"; c=$?; wait $!; echo "producer $? consumer $c"' sh "$RUN/cross-$p" "$RUN/cross-$c" "$RUN/shared" $f
		check "cross: $f ring, $p producer, $c consumer" "$(tail -1 "$RUN/cross-$p-$f.out")" "producer 0 consumer 0"
	done; done; fi
fi
on asan && full asan -arch "$HOST_ARCH" -O1 -fsanitize=address,undefined -fno-sanitize-recover=all
if on tsan; then
	# Without the first four cases a clean run would prove nothing: this ThreadSanitizer does not see memcpy, which dh_shared.h does not use.
	want=$((want + TSAN)); echo "== tsan"; export TSAN_OPTIONS="halt_on_error=0 abort_on_error=0 exitcode=66"
	# -fno-inline: the reports name the function whose code raced, and an inlined dh_shared_in would appear under its caller's name.
	T=(-arch "$HOST_ARCH" -O1 -fno-inline -fsanitize=thread)
	raced() { awk -v now="$2" -v was="$3" '/^WARNING: ThreadSanitizer: data race/ { inrep = 1; part = 0; a = b = "" } # $1: output, $2: "OP FUNCTIONS" of the access, $3: of the earlier one
		function hit(w, s, q) { split(w, q, " "); return s ~ ("^" q[1]) && s ~ /#0 dh_shared_(in|out) / && s ~ (" (" q[2] ") ") }
		inrep && /^  (Read|Write|Previous read|Previous write) of size/ { part = /Previous/ ? 2 : 1; $1 = $1; sub(/^Previous /, ""); s = toupper(substr($0, 1, 1)) substr($0, 2); if (part == 1) a = s; else b = s; next }
		inrep && /^$/ { part = 0 } part == 1 { a = a " " $0 " " } part == 2 { b = b " " $0 " " }
		inrep && /^SUMMARY/ { inrep = 0; if (hit(now, a) && hit(was, b)) n++ } END { print n ? "yes" : "no" }' "$1"; }
	for m in ACQUIRE RELEASE; do
		build tsan-$m "${T[@]}" -DRELAX_$m && { bound 400 "$RUN/tsan-$m.out" "$RUN/tsan-$m" threads; 
			check "tsan: a relaxed $m is reported, a record read against its write" "$(raced "$RUN/tsan-$m.out" "Read dh_ring_pop|dh_ring_peek|dh_ring_read" "Write dh_ring_push|dh_ring_write")" yes
			check "tsan: a relaxed $m is reported, space written against its earlier read" "$(raced "$RUN/tsan-$m.out" "Write dh_ring_push|dh_ring_write" "Read dh_ring_pop|dh_ring_peek|dh_ring_read")" yes; }
	done
	build tsan "${T[@]}" && { relay tsan tsan threads; relay tsan tsan attack
		check "tsan: reports in the threads run" "$(grep -c 'WARNING: ThreadSanitizer' "$RUN/tsan-threads.out")" 0; check "tsan: reports in the attack run" "$(grep -c 'WARNING: ThreadSanitizer' "$RUN/tsan-attack.out")" 0; }
fi
echo "== $n cases run (expected $want), $bad failed"
[ "$n" -eq "$want" ] || { echo "FAIL case count: ran $n, expected $want"; bad=$((bad + 1)); }
[ "$bad" -eq 0 ]

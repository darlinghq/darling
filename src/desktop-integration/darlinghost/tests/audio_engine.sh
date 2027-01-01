#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Audio engine proof: provider/audio on arm64, on x86_64 (Rosetta on an arm64 host), under ASan+UBSan and under ThreadSanitizer.
# Usage: audio_engine.sh [--no-device] [--only arm64|x86_64|asan|tsan]   --no-device: leave out every case that opens the output device (the mode "device", 66 cases a
# configuration, and the 5 red proofs of the own balance that need the device); the last line says so. The other modes are offscreen.
# Prints one line per case, keeps going after a failure, and exits 1 if a case failed or the number of cases is not the expected one.
# Builds into a fresh build-macos/darlinghost/audio-* directory. Never plays a sound: the device cases feed digital silence.
set -uo pipefail
OFFSCREEN=230 DEVICE=66 # cases per configuration: the offscreen modes, and the device mode (a host without an output device prints one SKIP for it)
D="$(cd "$(dirname "$0")/.." && pwd)"; REPO="$(cd "$D/../../.." && pwd)"; . "$REPO/src/startup/mldr/macos/host/host_arch.sh"
ONLY=; NODEV=0
if [ "${1:-}" = --no-device ]; then NODEV=1; shift; fi
case "${1:-}" in "") ;; --only) ONLY=${2:-}; case "$ONLY" in arm64 | x86_64 | asan | tsan) ;; *) ONLY=bad ;; esac ;; *) ONLY=bad ;; esac
[ "$ONLY" != bad ] && [ $# -le 2 ] || { echo "usage: audio_engine.sh [--no-device] [--only arm64|x86_64|asan|tsan]" >&2; exit 2; }
mkdir -p "$REPO/build-macos/darlinghost" && RUN=$(mktemp -d "$REPO/build-macos/darlinghost/audio-$(date +%Y%m%d-%H%M%S)-XXXX") || { echo "FAIL cannot create a run directory" >&2; exit 2; }
n=0; bad=0; want=0
on() { [ -z "$ONLY" ] || [ "$ONLY" = "$1" ]; }
run() { # $1: configuration, $2...: compiler flags
	local cfg=$1 out="$RUN/$1.out" l; want=$((want + OFFSCREEN)); echo "== $cfg"
	clang -std=c11 -g -Wall -Wextra -Werror -D_DARWIN_C_SOURCE -DDH_AENG_TEST_HOOKS -I"$D/include" -I"$D/provider/audio" "${@:2}" "$D/tests/audio_engine_test.c" "$D/provider/audio/dh_audio_engine.c" \
		"$D/provider/audio/dh_audio_device.c" -framework CoreAudio -framework AudioToolbox -o "$RUN/$cfg" > "$RUN/build-$cfg.log" 2>&1 || { echo "FAIL build $cfg (see $RUN/build-$cfg.log)"; bad=$((bad + 1)); return; }
	relay "$cfg" "$out" check convert offscreen clock hostile wrap life devblock
	if [ $NODEV = 0 ]; then want=$((want + DEVICE)); relay "$cfg" "$RUN/$cfg-device.out" device; fi
	case $cfg in arm64) red "$cfg" ;; esac # not `[ ] && red`: the function would return 1 for every other configuration
}
red() { # the growth check must turn red when a test round leaks one thread, one port or one block: the proof that it can see a leak
	local cfg=$1 kind want_line
	for kind in thread port heap; do
		want=$((want + 1)); want_line=$([ $kind = thread ] && echo "median thread growth" || { [ $kind = port ] && echo "median live-port growth" || echo "median heap growth"; })
		DH_TEST_LEAK=$kind timeout 600 "$RUN/$cfg" life > "$RUN/$cfg-leak-$kind.out" 2>&1
		if grep -q "^FAIL life: $want_line" "$RUN/$cfg-leak-$kind.out"; then n=$((n + 1)); echo "ok   $cfg: red: a leaked $kind per round is caught"; else echo "FAIL $cfg: a leaked $kind per round went unseen"; n=$((n + 1)); bad=$((bad + 1)); fi
	done
	[ $NODEV = 1 ] || redown "$cfg"
	rawcheck
}
rawcalls() { # the files given: prints every raw allocation, release, semaphore, thread or AudioUnit call outside the counting wrappers (the wrappers are in dh_audio_engine_int.h; an AENG_COUNT within 3 lines counts the call)
	local f
	for f in "$@"; do
		awk -v F="$f" '{ l[NR] = $0; c[NR] = $0; sub(/\/\/.*/, "", c[NR]) }
			END { for (i = 1; i <= NR; i++) {
				x = c[i]
				if (x ~ /(^|[^_A-Za-z0-9])(malloc|calloc|realloc|reallocf|strdup|strndup|free|posix_memalign|aligned_alloc|asprintf|vasprintf|mach_port_allocate|dispatch_[a-z_]*create)[ \t]*\(/) { print F ":" i ": " l[i]; continue }
				if (x ~ /(semaphore_create|semaphore_destroy|pthread_create|pthread_join|AudioComponentInstanceNew|AudioComponentInstanceDispose)[ \t]*\(/) {
					ok = 0; for (j = i - 3; j <= i + 3; j++) if (j >= 1 && j <= NR && c[j] ~ /AENG_COUNT/) ok = 1
					if (!ok) print F ":" i ": " l[i] }
			} }' "$f"
	done
}
rawcheck() { # one case: the engine and device files have no raw call; one case: a planted plain malloc and a plain semaphore_create in a scratch copy are found
	local raw planted t=$RUN/rawplant
	want=$((want + 2)); n=$((n + 2))
	raw=$(rawcalls "$D/provider/audio/dh_audio_engine.c" "$D/provider/audio/dh_audio_device.c")
	if [ -z "$raw" ]; then echo "ok   raw allocation, semaphore, thread and AudioUnit calls only through the counting wrappers"; else echo "FAIL raw calls outside the counting wrappers:"; echo "$raw"; bad=$((bad + 1)); fi
	mkdir -p "$t" && cp "$D"/provider/audio/*.c "$t/" && printf 'void plant(void) { char *p = malloc(8); (void)p; }\n' >> "$t/dh_audio_engine.c" && printf 'void plant2(void) { semaphore_create(0, 0, 0, 0); }\n' >> "$t/dh_audio_device.c" && printf 'void plant3(void *p) { posix_memalign (&p, 16, 8); }\nvoid plant4(void) { asprintf (0, ""); }\nvoid plant5(void) { mach_port_allocate (0, 0, 0); }\n' >> "$t/dh_audio_device.c"
	planted=$(rawcalls "$t/dh_audio_engine.c" "$t/dh_audio_device.c" | wc -l)
	if [ "$planted" -eq 5 ]; then echo "ok   red: a plain malloc, semaphore_create, posix_memalign, asprintf and mach_port_allocate (also with a space before the bracket) are found"; else echo "FAIL a planted plain malloc and semaphore_create went unseen ($planted found)"; bad=$((bad + 1)); fi
}
redown() { # the engine's own balance must turn red when destroy skips one release in every Nth close: a block per start, a block per ten starts, a semaphore, a thread, a unit
	local cfg=$1 plant
	for plant in 1:1 1:10 2:10 3:10 4:10; do
		want=$((want + 1))
		DH_TEST_PLANT=$plant timeout 600 "$RUN/$cfg" own > "$RUN/$cfg-plant-${plant/:/-}.out" 2>&1
		if grep -q "^FAIL own-dev: own balance" "$RUN/$cfg-plant-${plant/:/-}.out" && { [ "${plant%%:*}" != 1 ] || grep -q "^FAIL own-off: own balance" "$RUN/$cfg-plant-${plant/:/-}.out"; }; then echo "ok   $cfg: red: a planted leak $plant in the engine's own balance is caught"
		else echo "FAIL $cfg: a planted leak $plant in the engine's own balance went unseen"; bad=$((bad + 1)); fi
		n=$((n + 1))
	done
}
relay() { # $1: configuration, $2: output file, $3...: modes
	local cfg=$1 out=$2 l rc seen=0 skips=0
	timeout 600 "$RUN/$cfg" "${@:3}" > "$out" 2>&1; rc=$?
	while IFS= read -r l; do case "$l" in
		"ok   "*) n=$((n + 1)); echo "ok   $cfg: ${l#ok   }" ;; "FAIL "*) n=$((n + 1)); bad=$((bad + 1)); seen=1; echo "FAIL $cfg: ${l#FAIL }" ;;
		"n/a  "*) n=$((n + 1)); echo "n/a  $cfg: ${l#n/a  }" ;;
		"SKIP "*) n=$((n + DEVICE)); skips=1; echo "SKIP $cfg: ${l#SKIP }" ;; *) echo "$cfg: $l" ;; esac; done < "$out"
	[ $rc -eq 0 ] || [ $seen -eq 1 ] || { echo "FAIL $cfg: exit status $rc (see $out)"; bad=$((bad + 1)); }
}
echo "== audio_engine.sh host=$HOST_ARCH run=$RUN"
if arch -arm64 /usr/bin/true 2> /dev/null; then on arm64 && run arm64 -arch arm64 -O2; fi # arch-lint: guest
if on x86_64; then if arch -x86_64 /usr/bin/true 2> /dev/null; then run x86_64 -arch x86_64 -O2; else echo "n/a: this host cannot run x86_64 programs"; fi; fi
on asan && run asan -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined
on tsan && run tsan -O1 -fsanitize=thread
echo "== $n cases, $bad failed, $want expected$([ $NODEV = 1 ] && echo "; NO DEVICE CASES RUN: the mode device and the own-balance red proofs were left out (--no-device)")"
[ $bad -eq 0 ] && [ $n -eq $want ] || exit 1

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The guest thread table (macos/guest_thr.c) and the signal frame probe guest_stop relies on. Plain clang, both hosts.
# Env: OUT (default build-macos/guest_thr), GS_SRC (directory of guest_thr.c, for mutants), GS_BUILD_ONLY=1.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
SRC="${GS_SRC:-$MLDR}"
OUT="${OUT:-$REPO/build-macos/guest_thr}"
. "$MLDR/host/host_arch.sh"
OUT="$OUT/$HOST_ARCH"
mkdir -p "$OUT"
clang -arch "$HOST_ARCH" -O2 -g -fsanitize=address -Wall -Wextra -Werror -I"$SRC" -I"$MLDR" "$HERE/guest_thr_unit.c" \
	-o "$OUT/guest_thr_unit"
clang -arch "$HOST_ARCH" -O2 -g -fsanitize=thread -Wall -Wextra -Werror -I"$SRC" -I"$MLDR" "$HERE/guest_thr_unit.c" \
	-o "$OUT/guest_thr_unit_tsan" # C6
[ -z "${GS_BUILD_ONLY:-}" ] || exit 0

# the frame order the QUIRK comment in host/ha_stop.h states
clang -arch "$HOST_ARCH" -O2 -Wall -Wextra -Werror -Wno-unused-parameter -I"$MLDR" "$HERE/guest_stop_probe.c" -o "$OUT/guest_stop_probe"
for mode in none unmapped ill; do
	P="$("$OUT/guest_stop_probe" "$mode" 2000)"
	echo "$P"
	# a trap's number is below SIGEMT, so its frame is built first: what is looked for is on the other side there
	side="under(EMT frame first, fault on top)"
	[ "$mode" != ill ] || side="over(fault first, EMT on top)"
	got="${P#*"$side: "}"
	if [[ "$got" == "sigtramp=0 handler_entry=0 elsewhere=0"* ]]; then
		echo "FAIL: $mode: no stacked delivery seen, nothing was checked"
		exit 1
	fi
	if [ "$mode" = ill ]; then
		[[ "$got" =~ ^"sigtramp="[1-9][0-9]*" handler_entry=0 " && "$P" =~ "handler_entry=0 elsewhere="[0-9]+" over" ]] ||
			{ echo "FAIL: $mode: the stacked frames are not as guest_stop_fault_entry assumes"; exit 1; }
	else
		[[ "$got" =~ ^"sigtramp="[1-9][0-9]*" handler_entry=0 elsewhere=0 over" ]] ||
			{ echo "FAIL: $mode: the stacked frames are not as guest_stop_fault_entry assumes"; exit 1; }
	fi
	[[ "$P" == *"=_sigtramp+0" ]] || { echo "FAIL: $mode: the interrupted pc is not the trampoline's entry"; exit 1; }
done

for r in C1 C2 C3 C4 C5 C6 C7; do
	bin="$OUT/guest_thr_unit"
	[ "$r" != C6 ] || bin="$OUT/guest_thr_unit_tsan"
	out="$(ASAN_OPTIONS=abort_on_error=0:exitcode=66:symbolize=0 TSAN_OPTIONS=abort_on_error=0:exitcode=66:symbolize=0 "$bin" "$r" 2>&1)" || { echo "FAIL $r"; echo "$out" | head -20; exit 1; }
	[[ "$out" =~ "ok $r checks="[1-9] ]] || { echo "FAIL $r: $out"; exit 1; }
	echo "$out"
done
echo "guest_thr: probe and 7 rows OK ($HOST_ARCH)"

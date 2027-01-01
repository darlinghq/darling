#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# The signal frame probe guest_stop relies on (guest_stop_probe.c). Plain clang, both hosts.
# Env: OUT (default build-macos/guest_thr).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
REPO="$(cd "$HERE/../../.." && pwd)"
MLDR="$REPO/src/startup/mldr/macos"
OUT="${OUT:-$REPO/build-macos/guest_thr}"
. "$MLDR/host/host_arch.sh"
OUT="$OUT/$HOST_ARCH"
mkdir -p "$OUT"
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

echo "guest_thr: probe OK ($HOST_ARCH)"

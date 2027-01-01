#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The Apple event of a launch in a 68k program, which waits for the first event call however long the program starts up. Gestalt('evnt') says that the Apple Event Manager is there, the program's handler for 'oapp'
# runs and AEProcessAppleEvent gives noErr; without a handler for 'oapp' it gives errAEEventNotHandled (-1708). Contract: Inside Macintosh:
# Interapplication Communication, "Responding to Apple Events" (gestaltAppleEventsPresent, the required events, AEProcessAppleEvent).
#   run.sh <scratch directory>          M68K_TC_PREFIX as build.sh
# Needs a Darling with DARLING_PPC and `darling` on PATH. Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory>}")
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
fail=0
# OAPP_HANDLER, SIZE flags (32-bit and 24-bit addressing)
for variant in "1 00c0" "0 4040"; do
	set -- $variant
	OAPP_HANDLER=$1 SIZE_FLAGS=$2 "$HERE/build.sh" "$WORK" > /dev/null
	rm -f "$WORK/AEVENT1.result"
	(cd "$WORK" && timeout 100 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/aevent1" > "$WORK/run.log" 2>&1) || true
	python3 -B -I - "$WORK/AEVENT1.result" "$1" <<'PY' || { grep -i "error\|stopped" "$WORK/run.log" | head -5; fail=1; }
import struct, sys
handled = sys.argv[2] == "1"
try:
	r = open(sys.argv[1], "rb").read()
except OSError:
	print("FAIL: OAPP_HANDLER=%s: no result" % sys.argv[2])
	sys.exit(1)
magic, gestalt, install, response, event_class, event_id, process, calls, early = struct.unpack(">4shhI4s4shhh", r[:26])
checks = (("magic", magic, b"AEV1"), ("Gestalt('evnt') error", gestalt, 0), ("gestaltAppleEventsPresent", response & 1, 1),
	("AEInstallEventHandler error", install, 0), ("event class", event_class, b"aevt"), ("event ID", event_id, b"oapp"),
	("AEProcessAppleEvent", process, 0 if handled else -1708), ("handler calls", calls, 1 if handled else 0), ("handler calls before the first event call", early, 0))
bad = [c for c in checks if c[1] != c[2]]
for name, got, want in bad:
	print("FAIL: OAPP_HANDLER=%s: %s is %r, not %r" % (sys.argv[2], name, got, want))
sys.exit(1 if bad else 0)
PY
done
[ $fail = 0 ] && echo "PASS: aevent1"
exit $fail

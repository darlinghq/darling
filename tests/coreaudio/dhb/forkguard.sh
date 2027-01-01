#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Every entry of the device answers a forked child before it takes a lock: each listed function has DH_CHILD_GUARD (or its own DHForked test) in its
# first three lines. Prints one line per entry; exits 1 if one lacks it (a new entry must be added here, too).
D="${1:-$(cd "$(dirname "$0")/../../../src/CoreAudio/CoreAudio/darlinghost" && pwd)}"; bad=0
for f in start stop destroyIOProcID running getCurrentTime translateTime getNearestStartTime validateFormat refreshFormat hasProperty setBufferSize setPropertyData getPropertyData nominalSampleRate; do
	hit=$(grep -h -A3 -E "AudioHardwareImplDH::$f\(|Float64 $f\(\)" "$D"/*.cpp "$D"/*.h | head -5 | grep -c -E "DHForked|DH_CHILD_GUARD")
	if [ "$hit" -ge 1 ]; then echo "ok   fork guard: $f"; else echo "FAIL fork guard: $f has no child guard"; bad=1; fi
done
exit $bad

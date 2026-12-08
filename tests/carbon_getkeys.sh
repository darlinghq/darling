#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_getkeys in its external form and holds the keys it expects while it compares GetKeys()
# with the state of the keys: a, Shift and Control are held for a moment.
#
#   [DISPLAY=:93]   carbon_getkeys.sh <command that runs carbon_getkeys external>
#
# Needs an X11 session with xdotool; the keys go through the X server, which is where the Darling window system
# reads the keyboard from.
set -u
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap 'kill $pid 2>/dev/null; xdotool keyup a Shift_L Control_L 2>/dev/null; rm -rf "$work"' EXIT

for _ in $(seq 300); do grep -q -E "^(READY|SKIP|FAIL)" "$out" && break; sleep 0.1; done
grep -q "^READY" "$out" || { cat "$out"; echo "FAIL: the test never became ready"; exit 1; }
sleep 1
xdotool keydown a
sleep 0.2
xdotool keydown Shift_L
sleep 0.2
xdotool keydown Control_L
for _ in $(seq 100); do grep -q "^HELD" "$out" && break; sleep 0.1; done
sleep 0.5
xdotool keyup Control_L
xdotool keyup Shift_L
xdotool keyup a

for _ in $(seq 300); do grep -q -E "^(PASS|FAILED)" "$out" && break; sleep 0.1; done
wait $pid
status=$?
cat "$out"
exit $status

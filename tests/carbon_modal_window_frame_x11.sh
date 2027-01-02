#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_modal_window_frame on the X server of $DISPLAY (with a window manager) and checks from the Motif hints of
# its windows that the fixed modal window asks for no frame and the movable one does not. Needs xdotool and xprop. Usage:
#   carbon_modal_window_frame_x11.sh <command that runs carbon_modal_window_frame>
set -u
out=$(mktemp)
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap "kill $pid 2>/dev/null; rm -f $out" EXIT
for _ in $(seq 600); do grep -q "^READY" "$out" && break; sleep 0.1; done
grep -q "^READY" "$out" || { cat "$out"; grep -q "^SKIP" "$out" && exit 0; echo "FAIL: the program never became ready"; exit 1; }
hints() { id=$(xdotool search --name "^$1\$" | head -1); [ -n "$id" ] && xprop -id "$id" _MOTIF_WM_HINTS 2>/dev/null; }
# unframed: the hints name the decorations (flag 2) and ask for none
unframed() { python3 -I -c '
import sys
v = [int(x, 0) for x in sys.argv[1].split("=", 1)[1].split(",")] if "=" in sys.argv[1] else []
sys.exit(0 if len(v) > 2 and v[0] & 2 and v[2] == 0 else 1)' "$1"; }
status=0
fixed=$(hints modal-fixed)
movable=$(hints modal-movable)
if unframed "$fixed"; then echo "PASS: the fixed modal window has no frame"
else echo "FAIL: the fixed modal window: $fixed"; status=1; fi
if [ -n "$movable" ] && ! unframed "$movable"; then echo "PASS: the movable modal window keeps its frame"
else echo "FAIL: the movable modal window: $movable"; status=1; fi
wait $pid
exit $status

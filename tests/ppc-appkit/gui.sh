#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Drives ppc_appkit_window (window.m, built by build.sh) with input, on X11 or on Wayland, and prints its output:
#
#   gui.sh <ppc_appkit_window, as a path in the guest> x11|wayland
#
# The guest is started with `darling shell`, so DPREFIX, PATH and the like are the caller's. The display server is the
# caller's too: for x11, DISPLAY names an X server with a window manager (Xvfb and xfwm4) and xdotool is used; for wayland,
# WAYLAND_DISPLAY (the full host path of the socket) and XDG_RUNTIME_DIR name a headless sway, wtype types and
# WAYLAND_POINTER is the wayland-pointer helper of darling-skills (guest-testing/scripts/wayland-pointer/build.sh), run
# for the whole test, for the pointer. WAYLAND_OUTPUT is the size of the output (default 1920x1080); the window opens
# in the middle of it. Exit status 0 when the program printed PASS.
set -u
PROGRAM=$1
MODE=$2
OUT=$(mktemp)
FIFO=$(mktemp -u)
cleanup() {
	[ -n "${POINTER_PID:-}" ] && kill "$POINTER_PID" 2>/dev/null
	exec 4>&- 2>/dev/null
	rm -f "$OUT" "$FIFO"
}
trap cleanup EXIT
darling shell env DARLING_APPKIT_BACKEND="$MODE" ${DISPLAY:+DISPLAY="$DISPLAY"} "$PROGRAM" 60 > "$OUT" 2>&1 &
GUEST_PID=$!
# up to 5 minutes (the ppc slices are interpreted): the program ends before it is ready only when it fails
for i in $(seq 600); do
	grep -q '^READY' "$OUT" && break
	kill -0 "$GUEST_PID" 2>/dev/null || break
	sleep 0.5
done
if ! grep -q '^READY' "$OUT"; then
	cat "$OUT"
	kill -0 "$GUEST_PID" 2>/dev/null && kill "$GUEST_PID" 2>/dev/null
	wait "$GUEST_PID"
	echo "FAIL: the program did not get ready (status $?)"
	exit 1
fi
if [ "$MODE" = wayland ]; then
	SIZE=${WAYLAND_OUTPUT:-1920x1080}
	mkfifo "$FIFO"
	"$WAYLAND_POINTER" < "$FIFO" > /dev/null &
	POINTER_PID=$!
	exec 4> "$FIFO"
	sleep 1
	# the text field has the keyboard focus: the text, then Return; -s: the pause the first key of a new keyboard needs.
	# The text has a character that is not ASCII, which the injectors read in a UTF-8 locale; with COMPOSE=1 it is made
	# of a dead key and a letter (the window system composes it)
	if [ "${COMPOSE:-}" = 1 ]; then
		wtype -s 300 ppc -k dead_acute -k e -k Return
	else
		LC_ALL=C.UTF-8 wtype -s 300 'ppcé' -k Return
	fi
	echo "move $((${SIZE%x*} / 2)) $((${SIZE#*x} / 2))" >&4
	sleep 0.5
	echo click >&4
	sleep 1
	# Command-J: the logo key is Command
	wtype -s 200 -M logo j -m logo
else
	WINDOW=$(xdotool search --sync --name "ppc AppKit" | head -1)
	eval "$(xdotool getwindowgeometry --shell "$WINDOW")"
	xdotool windowfocus "$WINDOW"
	sleep 0.5
	if [ "${COMPOSE:-}" = 1 ]; then
		xdotool type --delay 100 ppc
		xdotool key dead_acute e
	else
		LC_ALL=C.UTF-8 xdotool type --delay 100 'ppcé'
	fi
	xdotool key Return
	xdotool mousemove $((X + WIDTH / 2)) $((Y + HEIGHT / 2))
	sleep 0.5
	xdotool click 1
	sleep 1
	xdotool key super+j
fi
wait "$GUEST_PID"
cat "$OUT"
grep -q '^PASS' "$OUT"

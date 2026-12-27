#!/bin/sh
# Runs the command given as arguments, or exits with 77 (skipped) unless there is an X11 display with a window manager
# and no Wayland display (which Darling would use instead).
if [ -z "$DISPLAY" ] || [ -n "$WAYLAND_DISPLAY" ] ||
	! xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id'; then
	echo "no X11 window manager"
	exit 77
fi
exec "$@"

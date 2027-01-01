#!/bin/sh
# Runs the command given as arguments, or exits with 77 (skipped) when there is no X11 or Wayland display.
if [ -z "$DISPLAY$WAYLAND_DISPLAY" ]; then
	echo "no display"
	exit 77
fi
exec "$@"

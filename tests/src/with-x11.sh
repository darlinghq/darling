#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
# Runs the command given as arguments, or exits with 77 (skipped) without an X11 display or for the Wayland backend.
if [ -z "$DISPLAY" ] || [ "$DARLING_APPKIT_BACKEND" = wayland ]; then
	echo "needs X11"
	exit 77
fi
exec "$@"

#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
# Runs the command given as arguments for the Wayland backend, or exits with 77 (skipped) without a Wayland compositor.
if [ -z "$WAYLAND_DISPLAY" ]; then
	echo "needs Wayland"
	exit 77
fi
DARLING_APPKIT_BACKEND=wayland exec "$@"

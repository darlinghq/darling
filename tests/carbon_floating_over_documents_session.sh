#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the check of carbon_floating_over_documents that fits the session: the one for sway, or the one for an X11 window manager
# that tells its stacking order. Exits with 77 (skipped) in another session. Usage:
#   carbon_floating_over_documents_session.sh <command that runs carbon_floating_over_documents>
dir=$(cd "$(dirname "$0")" && pwd)
if [ -n "${WAYLAND_DISPLAY:-}" ]; then
	command -v swaymsg > /dev/null && swaymsg -t get_version > /dev/null 2>&1 || { echo "skipped: this Wayland session is not sway"; exit 77; }
	export WAYLAND_DEBUG=1
	exec bash "$dir/carbon_floating_over_documents.sh" "$@"
fi
[ -n "${DISPLAY:-}" ] && command -v xprop > /dev/null || { echo "skipped: no display, or no xprop"; exit 77; }
xprop -root _NET_SUPPORTING_WM_CHECK 2>&1 | grep -q "window id" || { echo "skipped: no window manager"; exit 77; }
exec bash "$dir/carbon_floating_over_documents_x11.sh" "$@"

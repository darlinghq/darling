#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_modal_parent on X11 with a window manager and checks that the modal dialog, shown before the
# floating window, is stacked above it (_NET_CLIENT_LIST_STACKING lists the windows bottom first). Usage (DISPLAY names an
# X server with an EWMH window manager, the container has been started for it):
#   carbon_modal_parent_x11.sh <command that runs carbon_modal_parent>
set -u
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap 'kill $pid 2>/dev/null; rm -rf "$work"' EXIT
for _ in $(seq 300); do grep -q '^READY' "$out" && break; sleep 0.2; done
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; exit 1; }
sleep 2
n=0 dialog= floating=
for w in $(xprop -root _NET_CLIENT_LIST_STACKING | sed 's/.*#//; s/,//g'); do
	n=$((n + 1))
	case $(xprop -id "$w" WM_NAME) in
		*'"modal-dialog"') dialog=$n ;;
		*'"modal-floating"') floating=$n ;;
	esac
done
[ -n "$dialog" ] && [ -n "$floating" ] || { echo "FAIL: windows missing (dialog=$dialog floating=$floating)"; exit 1; }
[ "$dialog" -gt "$floating" ] || { echo "FAIL: the dialog (position $dialog) is below the floating window (position $floating)"; exit 1; }
echo "PASS the dialog is above the floating window"

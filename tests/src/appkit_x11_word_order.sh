#!/bin/sh
# Copyright (C) 2026 Lubos Dolezel
# appkit_x11_word_order.sh <program>: runs appkit_x11_word_order with $DARLING_RUNNER on the X11 display and reads its
# window's _NET_WM_ICON. Skipped (77) without an X11 display, xdotool or xprop.
[ -n "$DISPLAY" ] && command -v xdotool >/dev/null && command -v xprop >/dev/null || { echo "SKIP no X11 display or tools"; exit 77; }
out=$(mktemp)
DARLING_APPKIT_BACKEND=x11 $DARLING_RUNNER "$1" >"$out" 2>&1 </dev/null &
pid=$!
for _ in $(seq 300); do grep -q '^READY$' "$out" && break; kill -0 $pid 2>/dev/null || break; sleep 0.1; done
# the first size of the icon: width, height, then its pixels. The window can be a moment behind the program.
icon= id=
for _ in $(seq 50); do
	id=$(xdotool search --name '^word-order-test$' | head -1)
	[ -n "$id" ] && icon=$(xprop -len 1000000 -id "$id" -notype -f _NET_WM_ICON 32c _NET_WM_ICON)
	case $icon in *=*) break ;; esac
	sleep 0.1
done
echo "window ${id:-none}: $(echo "$icon" | cut -c1-80)"
wait $pid; status=$?
cat "$out"; rm -f "$out"
pixel=$(echo "$icon" | sed 's/.*= //' | awk -F', ' '{ w = $1; print $(3 + int(w * w / 2 + w / 2)) }')
if [ "$pixel" = 4294901760 ]; then
	echo "PASS the icon is red"
else
	echo "FAIL the icon's middle pixel is '$pixel', not 4294901760 (opaque red)"; status=1
fi
exit $status

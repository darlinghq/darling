#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs the guest test carbon_floating_over_documents on X11 with a window manager and checks that the floating window is
# stacked above both documents (_NET_CLIENT_LIST_STACKING lists the windows bottom first) and that no document is
# transient for it. Usage (DISPLAY names an X server with an EWMH window manager, the container has been started for it):
#   carbon_floating_over_documents_x11.sh <command that runs carbon_floating_over_documents>
set -u
work=$(mktemp -d)
out=$work/out
"$@" > "$out" 2>&1 < /dev/null &
pid=$!
trap 'kill $pid 2>/dev/null; rm -rf "$work"' EXIT
for _ in $(seq 300); do grep -q '^READY' "$out" && break; sleep 0.2; done
grep -q '^READY' "$out" || { echo "FAIL: the test never became ready"; cat "$out"; exit 1; }
sleep 2
n=0 tools= first= second= toolsid=
for w in $(xprop -root _NET_CLIENT_LIST_STACKING | sed 's/.*#//; s/,//g'); do
	n=$((n + 1))
	case $(xprop -id "$w" WM_NAME) in
		*'"floating-tools"') tools=$n toolsid=$w ;;
		*'"floating-first"') first=$n firstid=$w ;;
		*'"floating-second"') second=$n secondid=$w ;;
	esac
done
[ -n "$tools" ] && [ -n "$first" ] && [ -n "$second" ] || { echo "FAIL: windows missing (tools=$tools first=$first second=$second)"; exit 1; }
[ "$tools" -gt "$first" ] && [ "$tools" -gt "$second" ] || { echo "FAIL: the floating window (position $tools) is below a document ($first, $second)"; exit 1; }
for w in $firstid $secondid; do
	case $(xprop -id "$w" WM_TRANSIENT_FOR) in
		*"# $(printf '0x%x' "$toolsid")"*) echo "FAIL: a document is transient for the floating window"; exit 1 ;;
	esac
done
echo "PASS the floating window is above the documents"

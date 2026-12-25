#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Runs one of the guest tests uikit_input_* and makes the input it asks for with the window system.
#
#   KEYS_MODE=x11  DISPLAY=:N  uikit_input.sh <command that runs the test>
#   KEYS_MODE=sway KEYS_INJECTOR=<virtual-keyboard-keys> VIRTUAL_POINTER=<wayland-virtual-pointer>
#       uikit_input.sh <command>
#       on the headless sway named by $WAYLAND_DISPLAY and $SWAYSOCK, whose windows float
#
# X11 needs xdotool and a window manager; sway needs swaymsg and the virtual-keyboard-keys and
# wayland-virtual-pointer helpers of src/external/cocotron/tests. Command is the Super key, Option the Alt key.
set -u
mode=${KEYS_MODE:-x11}
work=$(mktemp -d)
mkfifo "$work/out"
"$@" > "$work/out" 2>&1 < /dev/null &
pid=$!
keyboard=
trap 'kill $pid $keyboard 2>/dev/null; rm -rf "$work"' EXIT
pointer() { :; }
if [ "$mode" != x11 ]; then
	# A headless sway has no pointer of its own: this one lasts as long as the test.
	mkfifo "$work/pointer"
	"${VIRTUAL_POINTER:?the virtual pointer helper}" < "$work/pointer" > /dev/null &
	exec 3> "$work/pointer"
	pointer() { echo "$*" >&3; sleep 0.02; }
	# Likewise a keyboard that stays, so that the program keeps its wl_keyboard between the keys.
	"${KEYS_INJECTOR:?the key injector}" 1 w170000 &
	keyboard=$!
fi

name= win= wx=0 wy=0 bar=0 dw=0 dh=0

evdev() {
	case $1 in shift) echo 42 ;; ctrl) echo 29 ;; alt) echo 56 ;; super) echo 125 ;; esac
}

find_window() {
	for _ in $(seq 100); do
		if [ "$mode" = x11 ]; then
			win=$(xdotool search --name "^$name\$" 2>/dev/null | head -1)
			if [ -n "$win" ]; then
				xdotool windowactivate --sync "$win" 2>/dev/null
				xdotool windowfocus --sync "$win" 2>/dev/null
				# The content is at the bottom of the window, below a menu bar inside it.
				bar=$(( $(xdotool getwindowgeometry --shell "$win" | sed -n 's/^HEIGHT=//p') - content ))
				wy=$bar
				return 0
			fi
		else
			win=$(swaymsg -t get_tree | python3 -I -c '
import json, sys
def walk(node):
    if node.get("name") == sys.argv[1]:
        r, w = node["rect"], node["window_rect"]
        bar = w["height"] - int(sys.argv[2])
        # a resize counts the borders and title that sway draws
        print(r["x"] + w["x"], r["y"] + w["y"] + bar, bar, r["width"] - w["width"], r["height"] - w["height"] + node["deco_rect"]["height"])
    for child in node.get("nodes", []) + node.get("floating_nodes", []):
        walk(child)
walk(json.load(sys.stdin))' "$name" "$content" | head -1)
			if [ -n "$win" ]; then
				read -r wx wy bar dw dh <<< "$win"
				swaymsg -q "[title=\"^$name\$\"] focus"
				return 0
			fi
		fi
		sleep 0.1
	done
	echo "FAIL: no window named $name"
	exit 1
}

move() {
	if [ "$mode" = x11 ]; then
		xdotool mousemove --window "$win" "$1" $((wy + $2))
	else
		pointer abs $((wx + $1)) $((wy + $2))
	fi
}

button() {	# press|release
	if [ "$mode" = x11 ]; then
		xdotool "mouse$([ "$1" = press ] && echo down || echo up)" 1
	else
		pointer button 272 $([ "$1" = press ] && echo 1 || echo 0)
	fi
}

# modifiers held around a command
held() {
	local mods=$1 m
	shift
	if [ "$mods" = - ]; then
		"$@"
	elif [ "$mode" = x11 ]; then
		for m in ${mods//+/ }; do xdotool keydown "$m"; done
		"$@"
		for m in ${mods//+/ }; do xdotool keyup "$m"; done
	else
		local down= up=
		for m in ${mods//+/ }; do down="$down $(evdev "$m"):1"; up="$up $(evdev "$m"):0"; done
		# Hold for longer than the command takes to start.
		"${KEYS_INJECTOR:?the key injector}" 1 $down w1400 $up &
		local injector=$!
		sleep 1
		"$@"
		wait $injector
	fi
}

clicks() {
	local i
	if [ "$mode" = x11 ]; then
		xdotool click --repeat "$1" --delay 80 1
	else
		for ((i = 0; i < $1; i++)); do button press; button release; sleep 0.05; done
	fi
}

press_key() {
	local mods=$1 keysym=$2 code=$3 m down= up=
	if [ "$mode" = x11 ]; then
		if [ "$mods" = - ]; then xdotool key "$keysym"; else xdotool key "$mods+$keysym"; fi
	else
		if [ "$mods" != - ]; then
			for m in ${mods//+/ }; do down="$down $(evdev "$m"):1"; up="$(evdev "$m"):0 $up"; done
		fi
		"${KEYS_INJECTOR:?the key injector}" 20 $down "$code:1" "$code:0" $up
	fi
}

status=1
while IFS= read -r -t 160 line; do
	echo "$line"
	read -r command a b c d <<< "$line"
	case $command in
	@ready)
		name=$a
		content=$b
		sleep 0.5
		find_window ;;
	@click)
		move "$a" "$b"
		held "$d" clicks "$c" ;;
	@drag)
		move "$a" "$b"
		sleep 0.1
		button press
		sleep 0.1
		move $(( (a + c) / 2 )) $(( (b + d) / 2 ))
		sleep 0.1
		move "$c" "$d"
		sleep 0.1
		button release ;;
	@move)
		move "$a" "$b" ;;
	@finger)
		# a scroll of two fingers on a touchpad that lifts at once; only Wayland has it
		[ "$mode" = x11 ] || pointer finger $((wx + a)) $((wy + b)) "$c" ;;
	@rightclick)
		move "$a" "$b"
		if [ "$mode" = x11 ]; then
			xdotool click 3
		else
			pointer button 273 1
			pointer button 273 0
		fi ;;
	@resize)
		# the size of the content: the window adds the menu bar
		if [ "$mode" = x11 ]; then
			xdotool windowsize "$win" "$a" $((b + bar))
		else
			swaymsg -q "[title=\"^$name\$\"] resize set $((a + dw)) px $((b + bar + dh)) px"
		fi ;;
	@wheel)
		move "$a" "$b"
		sleep 0.2
		if [ "$mode" = x11 ]; then
			if [ "$c" -gt 0 ]; then xdotool click --repeat "$c" 5; else xdotool click --repeat $((-c)) 4; fi
		else
			pointer wheel 0 "$c"
		fi ;;
	@key)
		press_key "$a" "$b" "$c" ;;
	PASS) status=0 ;;
	esac
done < "$work/out"
wait $pid
exit $status

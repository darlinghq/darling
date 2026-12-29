#!/bin/bash
# Copyright (C) 2026 Lubos Dolezel
#
# Looks at the screen and clicks while tests/src/carbon_window_own_definition.c runs: the window has the frame that its definition
# draws, gray and then blue with the highlighting, moves when the title strip is dragged, and closes at its box.
# Usage: carbon-window-own-definition.sh <command that runs carbon_window_own_definition_i386>
# With WAYLAND_DISPLAY set the screen is read with grim and clicked with VIRTUAL_POINTER (the built tests/wayland-virtual-pointer.c of
# cocotron), else with ImageMagick's import and xdotool. Needs python3, and nothing else that is pure blue on the screen.
set -u
work=$(mktemp -d)
status=0
pointer_pid=
trap '[ -n "$pointer_pid" ] && kill $pointer_pid 2>/dev/null; rm -rf "$work"' EXIT
if [ -n "${WAYLAND_DISPLAY:-}" ]; then
	pointer=${VIRTUAL_POINTER:?path of the built wayland-virtual-pointer helper}
	mkfifo "$work/fifo"
	"$pointer" < "$work/fifo" > "$work/pointer" 2>&1 &
	pointer_pid=$!
	exec 4> "$work/fifo"
fi

capture() {
	if [ -n "${WAYLAND_DISPLAY:-}" ]; then grim -t ppm "$work/screen.ppm"; else import -window root -depth 8 "$work/screen.ppm"; fi
}
# Prints "x y width height" of the box around the pixels of the color (six hex digits)
find_color() {
	python3 -I - "$work/screen.ppm" "$1" <<'PY'
import sys
data = open(sys.argv[1], 'rb').read()
header = data.split(None, 4)
width, height = int(header[1]), int(header[2])
pixels = data[len(data) - width * height * 3:]
color = bytes.fromhex(sys.argv[2])
pattern = color * 3
def pixel_match(row, at, step):
    # only matches that start on a pixel
    while at >= 0 and at % 3:
        at = row.find(pattern, at + 1) if step > 0 else row.rfind(pattern, 0, at + len(pattern) - 1)
    return at
rows, columns = [], []
for y in range(height):
    row = pixels[3 * width * y:3 * width * (y + 1)]
    first = pixel_match(row, row.find(pattern), 1)
    if first >= 0:
        rows.append(y)
        columns += [first // 3, pixel_match(row, row.rfind(pattern), -1) // 3 + 2]
if rows:
    print(min(columns), rows[0], max(columns) - min(columns) + 1, rows[-1] - rows[0] + 1)
PY
}
check() {
	if [ "$2" = "$3" ]; then echo "PASS: $1: $2"; else echo "FAIL: $1: ${2:-nothing}, not $3"; status=1; fi
}
next() {
	while read -r -t 90 line <&3; do
		case $line in "$1"*) echo "$line"; return;; esac
		case $line in STRUCTURE*) echo "$line" > "$work/structure";; LOCAL*) echo "$line" > "$work/local";; esac
	done
}

exec 3< <("$@" 2>&1 < /dev/null)
next "HILITE 0" > /dev/null
check "structure region" "$(cat "$work/structure" 2>/dev/null)" "STRUCTURE -4 -16 4 4"
check "regions calculated in local coordinates" "$(cat "$work/local" 2>/dev/null)" "LOCAL -4 -16 4 4 0 0"
sleep 2; capture
check "gray frame while not highlighted: width and height" "$(find_color 808080 | cut -d' ' -f3,4)" "168 100"
next "HILITE 1" > /dev/null
sleep 2; capture
read -r x y w h <<< "$(find_color 0000ff)"
check "blue frame while highlighted: width and height" "${w:-} ${h:-}" "168 100"
check "the definition's box" "$(find_color ffff00)" "$((x + 6)) $((y + 3)) 10 10"
next READY > /dev/null
[ -n "$x" ] || exit 1

sx=$((x + 80)) sy=$((y + 8))
if [ -n "${WAYLAND_DISPLAY:-}" ]; then
	echo "drag $sx $sy 30 20" >&4
else
	xdotool mousemove $sx $sy; sleep 0.3; xdotool mousedown 1; sleep 0.3
	for i in 1 2 3 4 5 6; do xdotool mousemove $((sx + 5 * i)) $((sy + i * 10 / 3)); sleep 0.1; done
	sleep 0.3; xdotool mouseup 1
fi
check "title strip hit" "$(next 'HIT ')" "HIT 4"
sleep 2; capture
# a window manager that moves the window itself may start to count at the first motion it sees
read -r nx ny _ <<< "$(find_color 0000ff)"
dx=$((${nx:-0} - x)) dy=$((${ny:-0} - y))
moved=no
[ $dx -ge 20 ] && [ $dx -le 30 ] && [ $dy -ge 13 ] && [ $dy -le 20 ] && moved=yes
check "dragged frame moved with the pointer ($dx, $dy of 30, 20)" $moved yes
read -r x y w h <<< "$(find_color 0000ff)"

cx=$((x + 11)) cy=$((y + 8))
if [ -n "${WAYLAND_DISPLAY:-}" ]; then
	echo "$cx $cy" >&4
else
	xdotool mousemove $cx $cy; sleep 0.3; xdotool mousedown 1; sleep 0.15; xdotool mouseup 1
fi
check "box hit" "$(next 'HIT ')" "HIT 6"
check "box tracked" "$(next 'GOAWAY ')" "GOAWAY 1"
[ -n "$(next DONE)" ] || { echo "FAIL: the program did not end"; status=1; }
exit $status

#!/usr/bin/env bash
# Proves the offsets and sizes in src/startup/mldr/emu/emu_x11_layout.h against the real Xlib.h: the i386 table against
# clang --target=i386-linux-gnu, the host table against the host target. Exits 77 with a SKIP line when clang or the X11
# headers are missing, so a caller can count the skip; a static assertion failure is a FAIL. The i386 pass is freestanding
# (a stub sys/types.h, the host include dir only after clang's own headers), so no target libc headers are needed.
#
#   tests/mldr/emu-x11-layout-probe.sh
set -u

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cc=${CC:-clang}
inc=${X11_INCLUDE_DIR:-/usr/include}
src=$root/tests/mldr/emu_x11_layout_probe.c

if ! command -v "$cc" > /dev/null 2>&1; then
	echo "SKIP emu-x11-layout-probe: $cc not found"
	exit 77
fi
if [ ! -f "$inc/X11/Xlib.h" ] || [ ! -f "$inc/X11/Xutil.h" ]; then
	echo "SKIP emu-x11-layout-probe: X11/Xlib.h or X11/Xutil.h not found under $inc (set X11_INCLUDE_DIR)"
	exit 77
fi
if [ ! -f "$root/src/startup/mldr/emu/emu_x11_layout.h" ]; then
	echo "FAIL emu-x11-layout-probe: emu_x11_layout.h is missing from the tree"
	exit 1
fi

status=0
skipped=0
for pass in guest host; do
	flags=(-std=gnu11 -fsyntax-only "-I$inc" "-I$root/src/startup/mldr")
	[ $pass = guest ] && flags=(-nostdlibinc -ffreestanding "-I$root/tests/mldr/emu-x11-probe-include" -std=gnu11 -fsyntax-only
		-idirafter "$inc" "-I$root/src/startup/mldr" --target=i386-linux-gnu -DPROBE_GUEST)
	if log=$("$cc" "${flags[@]}" "$src" 2>&1); then
		echo "PASS emu-x11-layout-probe: $pass layout matches the real headers"
	elif grep -q 'static assertion failed' <<< "$log"; then
		echo "$log"
		echo "FAIL emu-x11-layout-probe: $pass layout does not match the real headers"
		status=1
	elif grep -q 'file not found' <<< "$log"; then
		echo "SKIP emu-x11-layout-probe: $pass pass has missing headers: $(grep -m1 'file not found' <<< "$log")"
		skipped=1
	else
		echo "$log"
		echo "FAIL emu-x11-layout-probe: $pass pass did not compile"
		status=1
	fi
done
[ $status = 0 ] && [ $skipped = 1 ] && exit 77
exit $status

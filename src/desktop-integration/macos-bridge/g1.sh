#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# G1a: the guest draws a scene with dmdraw.h into the dmfb mapping, the bridge dumps it offscreen (no window),
# check_g1.py compares exact pixels. Usage: g1.sh [arm64]. Fresh run dir under <repo>/build-macos/gui; nothing is deleted.
set -euo pipefail
export LC_ALL=C
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../../.." && pwd)"
BUILD="$ROOT/build-macos/gui"
[ "$(uname -m)" = "arm64" ] || { echo "FAIL: arm64 host expected"; exit 2; }
SDK="$(xcrun --show-sdk-path)"
mkdir -p "$BUILD"
RUN="$(mktemp -d "$BUILD/g1.XXXXXX")"
NSHM=0
FW=(-framework AppKit -framework QuartzCore -framework ImageIO -framework CoreGraphics)

# build_guest SRC OUT: the arm64 guest, freestanding, raw syscalls
build_guest() {
	clang -arch arm64 -O1 -Wall -Wextra -Werror -ffreestanding -fno-builtin -fno-stack-protector -nostdlib -Wl,-e,_main \
		-L"$SDK/usr/lib" -lSystem "$1/g1_guest.c" -o "$2/g1_guest" && codesign -s - -f "$2/g1_guest" 2> /dev/null
}

# scene OUT GUEST...: bridge spawns the guest (after --), dumps the raw frame and the PNG, both must match the golden
scene() {
	local o="$1"; shift
	NSHM=$((NSHM + 1)); rc=0
	perl -e 'alarm 60; exec @ARGV' "$RUN/bridge" --shm "$o/s$NSHM.shm" --render-to "$o/g1.png" --dump-bgra "$o/g1.raw" -- "$@" '{shm}' 2> "$o/err" || rc=$?
	[ "$rc" = 0 ] || { echo "bridge rc=$rc: $(head -c 300 "$o/err")"; return 1; }
	grep -q '3 accepted, 0 rejected' "$o/err" || { echo "unexpected counts: $(cat "$o/err")"; return 1; }
	python3 -I "$HERE/check_g1.py" raw "$o/g1.raw" || return 1
	python3 -I "$HERE/check_g1.py" png "$o/g1.png" || return 1
}

echo "===== G1a scene (dmdraw.h, offscreen)"
echo "== build"
clang -arch arm64 -O1 -Wall -Wextra -Werror -fobjc-arc "${FW[@]}" "$HERE/bridge.m" -o "$RUN/bridge" && codesign -s - -f "$RUN/bridge" 2> /dev/null || { echo "FAIL: bridge build"; exit 2; }
build_guest "$HERE" "$RUN" || { echo "FAIL: guest build"; exit 2; }
echo "== golden self-test"
python3 -I "$HERE/check_g1.py" selftest || { echo "FAIL: selftest"; exit 4; }
echo "== arm64 guest is raw syscalls only"
[ -z "$(nm -u "$RUN/g1_guest" | grep -v ':$' || true)" ] || { echo "FAIL: guest imports symbols"; exit 5; }
echo "== arm64 scene: 3 frames, dirty rects, exact pixels"
scene "$RUN" "$RUN/g1_guest" || { echo "FAIL: arm64 scene"; exit 4; }
cp "$RUN/g1.raw" "$RUN/arm64.raw"

echo "== mutation probes: each edited guest copy must fail the scene check"
survived=0
# mut NAME FILE OLD NEW: the edit is made in a scratch copy of the sources, the original bridge is reused
mut() {
	local d="$RUN/mut/$1"
	python3 -I "$HERE/mutate.py" "$HERE" "$d" "$2" "$3" "$4" || { echo "FAIL: mutation $1 did not apply"; exit 2; }
	build_guest "$d" "$d" || { echo "FAIL: mutation $1 does not build"; exit 2; }
	if scene "$d" "$d/g1_guest" > "$d/out" 2>&1; then echo "  SURVIVED: $1"; survived=$((survived + 1)); else echo "  killed: $1"; fi
}
# every drawing call of frames 1 and 2 removed in turn
while IFS= read -r n; do
	d="$RUN/mut/del$n"; mkdir -p "$d"
	for f in "$HERE"/*.[chm]; do cp "$f" "$d/"; done
	sed "${n}d" "$HERE/g1_guest.c" > "$d/g1_guest.c"
	build_guest "$d" "$d" || { echo "FAIL: deleting line $n does not build"; exit 2; }
	if scene "$d" "$d/g1_guest" > "$d/out" 2>&1; then echo "  SURVIVED: delete g1_guest.c:$n"; survived=$((survived + 1)); else echo "  killed: delete g1_guest.c:$n"; fi
done < <(grep -n -E '^	dm_(clear|rect|circle|line|outline|text)\(f,|^	dm_text\(&f,' "$HERE/g1_guest.c" | cut -d: -f1)
mut frame3-declared g1_guest.c 'H->dirty[0] = (dmfb_rect){1, 1, 1, 1};' 'H->dirty[0] = (dmfb_rect){100, 30, 16, 16};'
mut dirty-too-narrow g1_guest.c '(dmfb_rect){60, 160, 130, 14}' '(dmfb_rect){60, 160, 129, 14}'
mut dirty-too-narrow2 g1_guest.c '(dmfb_rect){200, 172, 23, 7}' '(dmfb_rect){200, 172, 22, 7}'
mut dirty-too-short g1_guest.c '(dmfb_rect){200, 172, 23, 7}' '(dmfb_rect){200, 172, 23, 6}'
mut one-dirty-rect g1_guest.c 'set_frame(W, Hh, W * 4, 2);' 'set_frame(W, Hh, W * 4, 1);'
mut circle-body dmdraw.h '		dm_span(f, cx, cy + y, x, argb);
' '		(void)0;
'
mut line-dx dmdraw.h 'int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1,' 'int32_t dx = x1 > x0 ? x1 - x0 + 1 : x0 - x1,'
mut blend-no-rounding dmdraw.h '* inv + 127u)' '* inv + 0u)'
mut glyph-row dmdraw.h '{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11110}, /* D */' '{0b11110, 0b10001, 0b10001, 0b10001, 0b10001, 0b10001, 0b11100}, /* D */'
mut text-advance dmdraw.h 'x += 6 * scale' 'x += 5 * scale'
mut scale-loops dmdraw.h 'x + col * scale, y + row * scale, scale, scale' 'x + row * scale, y + col * scale, scale, scale'
[ "$survived" = 0 ] || { echo "FAIL: $survived mutation(s) survived"; exit 4; }
echo "g1 OK"

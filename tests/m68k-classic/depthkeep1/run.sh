#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The remembered screen depth (classic_screen.h, GUESS S1): a 68k application without colour resources that switches the screen to 256
# colours and puts the depth back when it quits (code1.s) is launched again and again in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland).
#
#   run.sh <scratch directory> [model]    model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# The settings are written into the domain org.darlinghq.classic of the guest's user for the run and removed afterwards; the domain's
# ClassicScreenDepth and ClassicScreenSize must not be set. Prints PASS or FAIL lines; exits 0 when all pass.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
fail=0
forget() {
	for key in ClassicRememberedDepth.DKP1 ClassicScreenDepth.DKP1; do
		darling shell defaults delete $DOMAIN $key > /dev/null 2>&1 || true
	done
}
# launch DIR LABEL FOUND CALLS WIDTH NOTE
launch() {
	rm -f "$1/SCRDEPTH1.result"
	(cd "$1" && DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$1/depthkeep1" > "$1/run.log" 2>&1) || true
	python3 -B -I "$HERE/check_result.py" "$1/SCRDEPTH1.result" "$1/run.log" "$2" "$3" "$4" "$5" "$6" || fail=1
}
# expect KEY VALUE LABEL
expect() {
	darling shell defaults read $DOMAIN "$1" > "$WORK/value" 2>/dev/null || : > "$WORK/value"
	if [ "$(tr -d '\r\n' < "$WORK/value")" = "$2" ]; then echo "PASS: $3"; else echo "FAIL: $3: $1 is '$(cat "$WORK/value")', not '$2'"; fail=1; fi
}
"$HERE/build.sh" "$WORK/app" > /dev/null
"$HERE/build.sh" "$WORK/anon" none > /dev/null
"$HERE/build.sh" "$WORK/query" 3F3F3F3F > /dev/null
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
forget
launch "$WORK/app" "first launch: black and white, the program switches and puts the depth back" 1 2 512 no
expect ClassicRememberedDepth.DKP1 8 "the depth it switched to is remembered, not the one it put back"
launch "$WORK/app" "second launch: 256 colours, nothing to switch, the screen as large as before" 8 0 512 yes
expect ClassicRememberedDepth.DKP1 8 "it is still remembered"
darling shell defaults write $DOMAIN ClassicScreenDepth.DKP1 -string 2 > /dev/null 2>&1
launch "$WORK/app" "a setting wins over the remembered depth" 2 2 512 no
expect ClassicScreenDepth.DKP1 2 "the program's switch does not change the setting"
darling shell defaults write $DOMAIN ClassicScreenDepth.DKP1 -string auto > /dev/null 2>&1
launch "$WORK/app" "the setting auto: the remembered depth" 8 0 512 yes
forget
launch "$WORK/app" "forgotten: black and white again" 1 2 512 no
forget
for kind in anon query; do
	launch "$WORK/$kind" "no creator code of its own ($kind), first launch" 1 2 512 no
	launch "$WORK/$kind" "no creator code of its own ($kind), second launch: nothing is remembered" 1 2 512 no
done
exit $fail

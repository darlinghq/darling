#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The screen depth test: a pure 68k application (scrdepth1, see code1.s) is launched by the classic launcher in the guest of an installed Darling
# that has ppc in DARLING_EMU_GUESTS, with the resources and the settings of a case; it reports the depth of the main screen before and after InitGraf and
# after its event loop, qd.screenBits and the screen's low-memory globals, and check_result.py checks them and the launcher's line about an
# Automatic depth (classic_screen.h, GUESS S1). Needs a window system (DISPLAY, or WAYLAND_DISPLAY with DARLING_APPKIT_BACKEND=wayland).
#
#   run.sh <scratch directory> <case> [model]    model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   cases (Automatic):  auto-nosize (1 bit), auto-size (1), auto-ppat (8), auto-pict2 (8), auto-pict1 (1)
#   cases (settings):   set-1, set-2, set-4, set-8, set-16, set-32 (ClassicScreenDepth for every program), app-beats-global
#                       (ClassicScreenDepth.SDP1 4 over ClassicScreenDepth 16), app-auto (ClassicScreenDepth.SDP1 auto over ClassicScreenDepth 16)
#   cases (size):       size-auto-colour (640x480), size-auto-bw (512x342), set-4/set-8 give 640x480 and set-1/set-2 512x342 (the depth
#                       setting decides the era), size-global (ClassicScreenSize 800x600 over the colour era), size-app (ClassicScreenSize.SDP1 512x342
#                       over ClassicScreenSize 800x600), size-app-auto (ClassicScreenSize.SDP1 auto over ClassicScreenSize 800x600), size-bw-set
#                       (ClassicScreenSize 640x480 with a black-and-white program; classic_screen.h, GUESS S2)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# The settings are written into the domain org.darlinghq.classic of the guest's user for the run and removed afterwards.
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> <case> [model]}")
CASE=${2:?usage: run.sh <scratch directory> <case> [model]}
MODEL=${3:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
global=; app=; size_global=; size_app=; want_w=; want_h=
case $CASE in
	auto-nosize) res=; want=1; line=bw; want_w=512; want_h=342 ;;
	auto-size) res=size; want=1; line=bw; want_w=512; want_h=342 ;;
	auto-ppat) res=ppat; want=8; line=ppat; want_w=640; want_h=480 ;;
	auto-pict2) res=pict2; want=8; line=pict2; want_w=640; want_h=480 ;;
	auto-pict1) res=pict1; want=1; line=bw; want_w=512; want_h=342 ;;
	set-1|set-2|set-4|set-8|set-16|set-32)
		global=${CASE#set-}; want=$global; line=set
		if [ "$global" -ge 4 ]; then want_w=640; want_h=480; else want_w=512; want_h=342; fi
		# resources whose Automatic depth is not the one set, so that only the setting can give it
		if [ "$global" = 1 ]; then res=ppat; else res=; fi ;;
	app-beats-global) res=bndl; global=16; app=4; want=4; line=set-app; want_w=640; want_h=480 ;;
	app-auto) res=bndl,ppat; global=16; app=auto; want=8; line=ppat; want_w=640; want_h=480 ;;
	size-auto-colour) res=ppat; want=8; line=ppat; want_w=640; want_h=480 ;;
	size-auto-bw) res=; want=1; line=bw; want_w=512; want_h=342 ;;
	size-global) res=ppat; want=8; line=ppat; size_global=800x600; want_w=800; want_h=600 ;;
	size-app) res=bndl,ppat; want=8; line=ppat; size_global=800x600; size_app=512x342; want_w=512; want_h=342 ;;
	size-app-auto) res=bndl,ppat; want=8; line=ppat; size_global=800x600; size_app=auto; want_w=640; want_h=480 ;;
	size-bw-set) res=; want=1; line=bw; size_global=640x480; want_w=640; want_h=480 ;;
	*) echo "run.sh: unknown case $CASE" >&2; exit 2 ;;
esac
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" "$res" > /dev/null
rm -f "$WORK/SCRDEPTH1.result"
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
darling shell defaults delete $DOMAIN ClassicScreenDepth > /dev/null 2>&1 || true
darling shell defaults delete $DOMAIN ClassicScreenDepth.SDP1 > /dev/null 2>&1 || true
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1 || true
darling shell defaults delete $DOMAIN ClassicScreenSize.SDP1 > /dev/null 2>&1 || true
if [ -n "$size_global" ]; then
	darling shell defaults write $DOMAIN ClassicScreenSize -string "$size_global" > /dev/null 2>&1 || { echo "FAIL: scrdepth1 $CASE: the setting cannot be written"; exit 1; }
fi
if [ -n "$size_app" ]; then
	darling shell defaults write $DOMAIN ClassicScreenSize.SDP1 -string "$size_app" > /dev/null 2>&1 || { echo "FAIL: scrdepth1 $CASE: the setting cannot be written"; exit 1; }
fi
if [ -n "$global" ]; then
	darling shell defaults write $DOMAIN ClassicScreenDepth -int "$global" > /dev/null 2>&1 || { echo "FAIL: scrdepth1 $CASE: the setting cannot be written"; exit 1; }
fi
if [ -n "$app" ]; then
	if [ "$app" = auto ]; then type=-string; else type=-int; fi
	darling shell defaults write $DOMAIN ClassicScreenDepth.SDP1 $type "$app" > /dev/null 2>&1 || { echo "FAIL: scrdepth1 $CASE: the setting cannot be written"; exit 1; }
fi
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/scrdepth1" > "$WORK/run.log" 2>&1
rc=$?
darling shell defaults delete $DOMAIN ClassicScreenDepth > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenDepth.SDP1 > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenSize > /dev/null 2>&1
darling shell defaults delete $DOMAIN ClassicScreenSize.SDP1 > /dev/null 2>&1
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/SCRDEPTH1.result" "$WORK/run.log" "$CASE" "$want" "$line" $rc "$want_w" "$want_h"

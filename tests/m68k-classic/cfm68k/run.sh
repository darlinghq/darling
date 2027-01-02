#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The CFM-68K application fixture through the launcher (plan task C5-6): the application that build.sh makes is launched by LaunchCFMApp in the
# guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. Its main runs nineteen checks (one bit each: _BitXor, the jump table to segment 2
# and back, the vector twice, the callback through CallUniversalProc, the selector function, NewGestalt and Gestalt, a window, RegisterAppearanceClient, SetThemeWindowBackground, GetThemeMenuBarHeight, IsThemeInColor, DrawThemeFocusRect, NavLibraryVersion, NavGetDefaultDialogOptions and NavDisposeReply) and returns 0x7FFFF, so the
# launcher ends with status 255 and says "main returned 0x0007ffff". check_result.py checks both and the engine's trap trace. This is the only
# test that runs the PowerPC launcher binary on a CFM-68K application: no CI job installs Darling, so it is run by hand, once per host.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68020, 68030 (default), 68040 (68000 and 68010 are refused)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain); REZ, BOOST_PREFIX as for build.sh
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
case $MODEL in
68000|68010) echo "FAIL: CFM-68K needs a 68020 or later (RT 3-10), not a $MODEL" >&2; exit 2 ;;
esac
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
# The screen has 1 bit a pixel, the depth Automatic gives this program (no colour resources), whatever a run of another fixture left
# in the preferences: the fixture's DrawThemeFocusRect draws in the Window Manager port, which is the screen.
darling shell defaults write org.darlinghq.classic ClassicScreenDepth -int 1 > /dev/null 2>&1 || { echo "FAIL: cfm68k: the screen depth cannot be written"; exit 1; }
trap 'darling shell defaults delete org.darlinghq.classic ClassicScreenDepth > /dev/null 2>&1' EXIT
set +e
DARLING_M68K_TRACE=traps DARLING_M68K_MODEL=$MODEL timeout 180 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/cfm68k" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" $rc "$WORK/run.log"

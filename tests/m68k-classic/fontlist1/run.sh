#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
#
# The font menu test: a pure 68k application (fontlist1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It fills a font menu, and writes its items and their font numbers, and a font it asked for, to a file that this script checks:
# first without a setting, then with ClassicFonts "classic", asking for a font that is now missing from the menu, then with names in ClassicFontNames.
# Needs no display.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# The settings are written into the domain org.darlinghq.classic of the guest's user for the run and removed afterwards.
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
DOMAIN=org.darlinghq.classic
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
setting() { darling shell defaults write $DOMAIN "$1" -string "$2" > /dev/null 2>&1 < /dev/null || { echo "FAIL: fontlist1: $1 cannot be written"; exit 1; }; }
unset_all() { for key in ClassicFonts ClassicFontNames; do darling shell defaults delete $DOMAIN $key > /dev/null 2>&1 < /dev/null || true; done; }
unset_all
trap unset_all EXIT
run() {  # <name of the result> <the font to ask for>
	FONT_NAME=$2 "$HERE/build.sh" "$WORK" > /dev/null
	rm -f "$WORK/FONTLIST1.result" "$WORK/$1.result"
	set +e
	(cd "$WORK" && DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/fontlist1" > "$WORK/$1.log" 2>&1 < /dev/null)
	rc=$?
	set -e
	[ -f "$WORK/FONTLIST1.result" ] && mv "$WORK/FONTLIST1.result" "$WORK/$1.result"
	[ $rc = 0 ] || { echo "FAIL: fontlist1: the launcher exited with status $rc ($1)"; exit 1; }
}
run all Times
HIDDEN=$(python3 -B -I "$HERE/../common/check_fontlist.py" hidden "$WORK/all.result")
setting ClassicFonts classic
run classic "$HIDDEN"
setting ClassicFontNames "$HIDDEN, Courier"
run names Helvetica
python3 -B -I "$HERE/../common/check_fontlist.py" check "$HIDDEN" "$WORK/all.result" "$WORK/classic.result" "$WORK/names.result"

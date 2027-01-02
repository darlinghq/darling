#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2027 Lubos Dolezel
# Runs the font menu fixture (fixture_fontlist.h) through the installed LaunchCFMApp three times: without a setting, with ClassicFonts "classic",
# asking for a font that is then missing from the menu, and with names in ClassicFontNames. Needs a Darling with DARLING_PPC and the `darling`
# command on PATH (DPREFIX set). The settings are written into the domain org.darlinghq.classic of the guest's user for the run and removed
# afterwards.
#
#   check_fontlist_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
COMMON=$(dirname "$(realpath "$0")")/../m68k-classic/common
DOMAIN=org.darlinghq.classic
mkdir -p "$OUT/app"
"$MAKE" fontlist "$OUT/app/fontlist.pef"
setting() { darling shell defaults write $DOMAIN "$1" -string "$2" > /dev/null 2>&1 < /dev/null || { echo "FAIL: fontlist: $1 cannot be written"; exit 1; }; }
unset_all() { for key in ClassicFonts ClassicFontNames; do darling shell defaults delete $DOMAIN $key > /dev/null 2>&1 < /dev/null || true; done; }
unset_all
trap unset_all EXIT
run() {  # <name of the result> <the font to ask for>
	local name
	name=$(python3 -I -c 'import sys; n = sys.argv[1].encode("mac_roman"); print((bytes([len(n)]) + n).hex())' "$2")
	# a font family record (Inside Macintosh: Text, "The Font Family Resource") with an empty association table, and a font name resource
	python3 -B -I "$COMMON/mkrsrc.py" "$OUT/app/fontlist.pef.rsrc" "STR :128=hex:$name" \
		"FOND:3000::Fixture Own=hex:00000bb8$(printf '00%.0s' {1..48})ffff" "FONT:25600::Fixture Old=hex:" > /dev/null
	if ! timeout -s KILL 120 darling shell env "${ENV[@]}" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/fontlist.pef" < /dev/null > "$OUT/app/$1.result" 2> "$OUT/app/$1.log"; then
		echo "FAIL: LaunchCFMApp exited with an error ($1)"; head -5 "$OUT/app/$1.log"; exit 1
	fi
}
ENV=("$@")
run all Times
HIDDEN=$(python3 -B -I "$COMMON/check_fontlist.py" hidden "$OUT/app/all.result")
setting ClassicFonts classic
run classic "$HIDDEN"
setting ClassicFontNames "$HIDDEN, Courier"
run names Helvetica
python3 -B -I "$COMMON/check_fontlist.py" check "$HIDDEN" "$OUT/app/all.result" "$OUT/app/classic.result" "$OUT/app/names.result"

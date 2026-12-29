#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# The own-file fixture (fixture_own.h) as a PEF application started from a MacBinary file, on both ppc cores: what
# tests/m68k-classic/macbin1/run.sh checks of a 68k program. Needs a Darling with DARLING_PPC and `darling` on PATH (DPREFIX set).
#
#   check_macbinary_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
HERE=$(dirname "$(realpath "$0")")
M=$HERE/../m68k-classic/macbin1
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
fail=0
for core in interpreter jit; do
	W=$OUT/$core
	rm -rf "$W"
	mkdir -p "$W"
	"$MAKE" own "$W/data"
	printf 'near' > "$W/beside"
	python3 -B -I "$HERE/../m68k-classic/common/mkrsrc.py" "$W/own.rsrc" "STR :128=hex:0548656C6C6F" > /dev/null
	python3 -B -I "$M/mkbin.py" "$W/own.bin" own APPL MBN1 "$W/data" "$W/own.rsrc"
	cp "$W/own.bin" "$W/original.bin"
	for start in first second; do
		DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$LAUNCH" "/Volumes/SystemRoot$W/own.bin" \
			</dev/null > "$W/$start.result" 2> "$W/$start.err" || { echo "FAIL: $core: $start start exited with $?"; head -3 "$W/$start.err"; fail=1; }
	done
	cmp -s "$W/own.bin" "$W/original.bin" || { echo "FAIL: $core: the MacBinary file was changed"; fail=1; }
	if python3 -B -I "$M/check_result.py" "$W" MBN2 peff "$(stat -c %s "$W/own.rsrc")"; then
		echo "PASS: $core: a PEF program sees the forks of its MacBinary file"
	else
		fail=1
	fi
done
exit $fail

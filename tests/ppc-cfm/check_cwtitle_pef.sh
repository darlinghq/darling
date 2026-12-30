#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the C window title fixture (fixture_cwtitle.h) through the installed LaunchCFMApp on both ppc cores. Needs a Darling with DARLING_PPC, the
# `darling` command on PATH (DPREFIX set), and a window system, whose environment is passed as for check_winlist_pef.sh.
#
#   check_cwtitle_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
	echo "SKIP: no window system"; exit 77
fi
mkdir -p "$OUT/app"
"$MAKE" cwtitle "$OUT/app/cwtitle.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/app/cwtitle.pef" </dev/null > "$OUT/cwtitle_$core.bin" 2> "$OUT/cwtitle_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -5 "$OUT/cwtitle_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/cwtitle_$core.bin" <<'PY'
import sys
d = open(sys.argv[1], "rb").read()
def pstr(at): return d[at + 1:at + 1 + d[at]]
def cstr(at): return d[at:d.index(0, at)]
got = (pstr(480), pstr(544), cstr(608)) if len(d) == 1792 + 4 * 11 else len(d)
if got != (b"one", b"another", b"one"):
    print("FAIL: titles", got); sys.exit(1)
PY
	then echo "PASS: $core: the C forms of the window title"
	else echo "FAIL: $core: unexpected output"; fail=1; fi
done
exit $fail

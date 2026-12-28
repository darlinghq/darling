#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the volume size fixtures (fixture_volsize.h) through the installed LaunchCFMApp on both ppc cores: the Carbon application must see the startup
# volume as it is, the one that does not import CarbonLib as one of at most 65535 blocks of 32 KB. Needs a startup volume larger than 2 GB, a Darling
# with ppc in DARLING_EMU_GUESTS and the `darling` command on PATH (DPREFIX set).
#
#   check_volsize_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
fail=0
for kind in carbon classic; do
	"$MAKE" "volsize-$kind" "$OUT/volsize-$kind.pef"
	for core in interpreter jit; do
		DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
			"/Volumes/SystemRoot$OUT/volsize-$kind.pef" </dev/null > "$OUT/${kind}_$core.bin" 2> "$OUT/${kind}_$core.err" || {
			echo "FAIL: $kind $core: LaunchCFMApp exited with $?"; head -3 "$OUT/${kind}_$core.err"; fail=1; continue; }
		if python3 -I - "$OUT/${kind}_$core.bin" "$kind" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 82:
    sys.exit(1)
size, total = struct.unpack(">I", d[:4])[0], struct.unpack(">Q", d[74:])[0]
print("%d bytes in blocks of %d" % (total, size))
limit = 0xFFFF * 0x8000
ok = total > limit if sys.argv[2] == "carbon" else total == limit and size == 0x8000
sys.exit(0 if ok else 1)
PY
		then echo "PASS: $kind $core"
		else echo "FAIL: $kind $core: unexpected volume size"; od -An -tx1 "$OUT/${kind}_$core.bin"; fail=1; fi
	done
done
exit $fail

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the fixture of fragments in a data fork (fixture_cfrgdisk.h) through the installed LaunchCFMApp on both ppc cores.
# Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_cfrgdisk_pef.sh <make_fixture, built from make_fixture.c> <output directory>
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
mkdir -p "$OUT"
"$MAKE" cfrgdisk "$OUT/cfrgdisk"
"$MAKE" cfrgdisk-rsrc "$OUT/cfrgdisk.rsrc"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core darling shell /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/cfrgdisk" </dev/null > "$OUT/cfrgdisk_$core.bin" 2> "$OUT/cfrgdisk_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/cfrgdisk_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/cfrgdisk_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 92:
    sys.exit(1)
where, offset, length = struct.unpack(">3I", d[:12])
spec = d[12:82]
err, unmount = struct.unpack(">2i", d[84:92])
name = spec[7:7 + spec[6]]
# kOnDiskFlat at 64; the FSSpec names the file; the library loads; nsvErr
short = lambda v: (v & 0xFFFF) - 0x10000 if v & 0x8000 else v & 0xFFFF
ok = where == 1 and offset == 64 and length > 0 and name == b"cfrgdisk" and short(err) == 0 and short(unmount) == -35
if not ok:
    print(where, offset, length, name, short(err), short(unmount))
sys.exit(0 if ok else 1)
PY
	then echo "PASS: $core: the cfrg fragment ran with a disk locator, loaded the second one and called UnmountVol"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/cfrgdisk_$core.bin"; fail=1; fi
done
exit $fail

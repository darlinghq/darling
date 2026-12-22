#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the drive queue fixture (fixture_drvq.h) through the installed LaunchCFMApp on both ppc cores and checks the 36 bytes it writes: GetDrvQHdr names
# a queue whose first element is linked from qHead (and is qTail when the queue has one element), has qType 1, and repeats the drive number, driver
# reference number and file system ID that PBHGetVInfoSync gives the first volume. Needs a Darling with ppc in DARLING_EMU_GUESTS and the `darling`
# command on PATH (DPREFIX set).
#
#   check_drvq_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" drvq "$OUT/drvq.pef"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/drvq.pef" </dev/null > "$OUT/drvq_$core.bin" 2> "$OUT/drvq_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/drvq_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/drvq_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 36:
    print("expected 36 bytes, got %d" % len(d)); sys.exit(1)
qhead, qtail, qlink, type_drive, ref_fsid, size, flags, vinfo_drv, vinfo_fsid = struct.unpack(">9I", d)
qtype, drive = type_drive >> 16, type_drive & 0xFFFF
ref, fsid = ref_fsid >> 16, ref_fsid & 0xFFFF
checks = [
    ("qHead is the first element", qhead != 0),
    ("qTail is an element of the queue (the first when there is no link)", qtail != 0 and (qlink != 0 or qtail == qhead)),
    ("qType is 1: the size is in two words", qtype == 1),
    ("dQDrive is ioVDrvInfo of the first volume, not 0", drive != 0 and drive == vinfo_drv >> 16),
    ("dQRefNum is ioVDRefNum of the first volume", ref == vinfo_drv & 0xFFFF),
    ("dQFSID is ioVFSID of the first volume", fsid == vinfo_fsid >> 16),
    ("the size in blocks, dQDrvSz2 and dQDrvSz, is not 0", ((size & 0xFFFF) << 16 | size >> 16) != 0),
    ("the flag byte for a disk in the drive says that it cannot be ejected (8)", ((flags >> 16) & 0xFF) == 8),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the drive queue agrees with PBHGetVInfo"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/drvq_$core.bin"; fail=1; fi
done
exit $fail

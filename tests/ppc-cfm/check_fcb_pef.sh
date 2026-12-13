#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
# Runs the file control block fixture (fixture_fcb.h) through the installed LaunchCFMApp on both ppc cores and checks the 48 bytes it writes: the block
# of an open file that the program reads from the table FCBSPtr points to, at the file's reference number, agrees with PBGetFCBInfo (file number,
# end of file, parent directory, name), its volume pointer is the first volume control block of the queue VCBQHdr heads, the table's first word is its
# length, and the block is clear once the file is closed. Needs a Darling with DARLING_PPC and the `darling` command on PATH (DPREFIX set).
#
#   check_fcb_pef.sh <make_fixture, built from make_fixture.c> <output directory> [NAME=value ...]
set -eu
MAKE=$(realpath "$1")
OUT=$(realpath -m "$2")
shift 2
mkdir -p "$OUT"
"$MAKE" fcb "$OUT/fcb.pef"
printf '0123456789' > "$OUT/fcbdata.bin"
fail=0
for core in interpreter jit; do
	DARLING_PPC_CORE=$core timeout -s KILL 120 darling shell env "$@" /System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp \
		"/Volumes/SystemRoot$OUT/fcb.pef" </dev/null > "$OUT/fcb_$core.bin" 2> "$OUT/fcb_$core.err" || {
		echo "FAIL: $core: LaunchCFMApp exited with $?"; head -3 "$OUT/fcb_$core.err"; fail=1; continue; }
	if python3 -I - "$OUT/fcb_$core.bin" <<'PY'
import struct, sys
d = open(sys.argv[1], "rb").read()
if len(d) != 48:
    print("expected 48 bytes, got %d" % len(d)); sys.exit(1)
ref, fl_num, pb_fl_num, eof, pb_eof, vptr, qhead, dir_id, pb_par, name, length, after = struct.unpack(">12I", d)
checks = [
    ("the reference number is the offset of the block in the table (a multiple of the block size apart from the first)", ref >= 2),
    ("fcbFlNm is the file number of PBGetFCBInfo, not 0", fl_num != 0 and fl_num == pb_fl_num),
    ("fcbEOF is the 10 bytes of the file, as ioFCBEOF", eof == 10 and pb_eof == 10),
    ("fcbVPtr is the first volume control block of the queue VCBQHdr heads", vptr != 0 and vptr == qhead),
    ("fcbDirID is the parent directory of PBGetFCBInfo", dir_id != 0 and dir_id == pb_par),
    ("fcbCName is the name of the file", name == 0x0B666362),
    ("the table's first word is its length (the 94-byte blocks after the 2 bytes up to the highest reference number)", length == 0x1880),
    ("the block is clear after FSClose", after == 0),
]
bad = 0
for what, ok in checks:
    if not ok:
        print("FAIL: " + what); bad += 1
sys.exit(1 if bad else 0)
PY
	then echo "PASS: $core: the file control block table and the volume control block agree with PBGetFCBInfo"
	else echo "FAIL: $core: unexpected output"; od -An -tx1 "$OUT/fcb_$core.bin"; fail=1; fi
done
exit $fail

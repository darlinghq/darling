#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The Standard File eject test: attaches a floppy image of our own and launches a pure 68k application (sfeject1) with the classic launcher in
# the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS. The application's SFGetFile lists nine TEXT files, one more than fits;
# its dialog hook presses the Drive and Eject buttons and records their state. Needs a window system (the one of the caller's environment).
# No other floppy image may be attached: the drives are counted from 1.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK/app"
"$HERE/build.sh" "$WORK/app" > /dev/null
python3 -B - "$HERE/../common" "$HERE/../floppy1" "$WORK" <<'PY'
import os
import sys

sys.path[:0] = sys.argv[1:3]
import disks
import mkfloppy

with open(os.path.join(sys.argv[3], "SFEJECT.moof"), "wb") as f:
    volume = mkfloppy.empty_mfs(b"SFEJECT")
    f.write(mkfloppy.image(mkfloppy.MFM_1440K, disks.tracks(mkfloppy.MFM_1440K, volume)))
for i in range(9):
    name = os.path.join(sys.argv[3], "app", "file%d.txt" % i)
    open(name, "w").close()
    os.setxattr(name, "user.com.apple.FinderInfo", b"TEXTttxt" + bytes(24))
PY
rm -f "$WORK/app/SFEJECT1.result"
cd "$WORK/app"
trap 'timeout 60 darling shell hdiutil detach -quiet /Volumes/SFEJECT > /dev/null 2>&1 || true' EXIT
timeout 60 darling shell hdiutil attach -quiet "/Volumes/SystemRoot$WORK/SFEJECT.moof"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/app/sfeject1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/app/SFEJECT1.result" $rc

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The volumes test: a pure 68k application (vols1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS, with a classic HFS disk image attached (darling-dmg's fixture ClassicFixture). It lists the volumes through the File Manager,
# finds the image's volume by name and reads a file from it; it writes a result record that this script checks. Needs no display.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
IMAGE=$HERE/../../../src/external/darling-dmg/test/fixtures/classic-hfs.img.gz
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
gzip -dc "$IMAGE" > "$WORK/classic-hfs.img"
rm -f "$WORK/VOLS1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout -s KILL 120 darling shell /bin/sh -c "hdiutil attach -quiet '/Volumes/SystemRoot$WORK/classic-hfs.img' && '$LAUNCH' '/Volumes/SystemRoot$WORK/vols1'; rc=\$?; hdiutil detach -quiet /Volumes/ClassicFixture; exit \$rc" > "$WORK/run.log" 2>&1 < /dev/null
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/VOLS1.result" $rc

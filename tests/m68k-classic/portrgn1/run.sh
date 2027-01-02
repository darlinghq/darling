#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The port region test: a pure 68k application (portrgn1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. It gives the visRgn and clipRgn of ports that OpenPort and OpenCPort made to the region routines, and check_result.py checks the
# record it writes. SIZE_FLAGS=4000 (build.sh) runs it with 32-bit addressing.
#
#   run.sh <scratch directory> [model]   model is DARLING_M68K_MODEL: 68000 ... 68040 (default 68030)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
DOMAIN=org.darlinghq.classic
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK"/PORTRGN1.*
cd "$WORK"
# (the first command after the container stopped can fail while it starts)
darling shell true > /dev/null 2>&1 || sleep 3
set +e
DARLING_M68K_MODEL=$MODEL timeout 150 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/portrgn1" > "$WORK/run.log" 2>&1
set -e
rc=0
python3 -B -I "$HERE/check_result.py" "$WORK/PORTRGN1.result" || rc=1
exit $rc

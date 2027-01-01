#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The volume path test: a pure 68k application (vpath1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS, from a folder of the startup volume. It asks for items by partial pathnames with the startup volume's number and no
# directory ID; it writes a result record that this script checks. Needs no display.
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/VPATH1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout -s KILL 120 darling shell /bin/sh -c "d=\$(mktemp -d /private/tmp/vpath1.XXXXXX) && cp '/Volumes/SystemRoot$WORK/vpath1' '/Volumes/SystemRoot$WORK/vpath1.rsrc' \$d/ && cd \$d && { '$LAUNCH' \$d/vpath1; rc=\$?; cp VPATH1.result '/Volumes/SystemRoot$WORK/'; exit \$rc; }" > "$WORK/run.log" 2>&1 < /dev/null
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/VPATH1.result" $rc

#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# The packed dialog resources test: a pure 68k application (dlgpk1) is launched by the classic launcher in the guest of an installed Darling that has ppc in
# DARLING_EMU_GUESTS. Its 'DLOG', 'DITL', 'CNTL', 'PICT' and 'ICON' resources are stored packed and unpacked by the routine it puts in the check-load vector. It opens the
# dialog with GetNewDialog, and asks for a file with CustomGetFile and the same dialog ID; the hook cancels the dialog. It writes a result record that this script
# checks. Needs a window system (CustomGetFile shows the dialog): the environment of the caller (DISPLAY for x11; WAYLAND_DISPLAY, XDG_RUNTIME_DIR and
# DARLING_APPKIT_BACKEND=wayland for wayland).
#
#   run.sh <scratch directory> [model]          model is DARLING_M68K_MODEL: 68000, 68030 (default), 68040
#   SIZE_FLAGS      the SIZE flags in hex: 0080 (default, 32-bit addressing) or 4000 (24-bit addressing)
#   M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
MODEL=${2:-68030}
LAUNCH=/System/Library/Frameworks/Carbon.framework/Versions/A/Support/LaunchCFMApp
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/DLGPK1.result"
cd "$WORK"
set +e
DARLING_M68K_MODEL=$MODEL timeout 120 darling shell "$LAUNCH" "/Volumes/SystemRoot$WORK/dlgpk1" > "$WORK/run.log" 2>&1
rc=$?
set -e
python3 -B -I "$HERE/check_result.py" "$WORK/DLGPK1.result" $rc

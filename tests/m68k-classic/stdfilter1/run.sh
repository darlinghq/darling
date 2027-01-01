#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# GetStdFilterProc in a 68k program (stdfilter1): the procedure it gives hits the default item for a Return key, leaves a letter alone, and works
# as the filter procedure of ModalDialog. Runs in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, with a window system.
#
#   run.sh <scratch directory> [model]       M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
#                                            PRESS_RETURN    the command that presses Return in the window system
#                                                            (default: xdotool, for X11 with a window manager)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SFP1.result"
status=0
timeout -s KILL 120 "${DARLING:-darling}" shell /bin/sh -c "cd '/Volumes/SystemRoot$WORK' && DARLING_M68K_MODEL=${2:-68030} exec ./stdfilter1" </dev/null &
guest=$!
for i in $(seq 35); do	# ModalDialog waits for Return; one that comes before the dialog is up goes nowhere
	sleep 3
	kill -0 $guest 2>/dev/null || break
	${PRESS_RETURN:-xdotool key --delay 120 Return} >/dev/null 2>&1 || true
done
wait $guest || status=$?
python3 -B -I - "$WORK/SFP1.result" $status <<'PY'
import struct, sys
try:
    data = open(sys.argv[1], "rb").read()
    magic, err, proc, ret, ret_item, letter, modal = struct.unpack(">4shIBxhBxh", data[:18])
except (OSError, struct.error) as e:
    print("FAIL: no result (%s), exit status %s" % (e, sys.argv[2]))
    sys.exit(1)
got = (magic, err, proc != 0, ret != 0, ret_item, letter != 0, modal)
want = (b"SFP1", 0, True, True, 1, False, 1)
print("PASS" if got == want and sys.argv[2] == "0" else "FAIL: got %r, want %r, exit status %s" % (got, want, sys.argv[2]))
sys.exit(0 if got == want and sys.argv[2] == "0" else 1)
PY

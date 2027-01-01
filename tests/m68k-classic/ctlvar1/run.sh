#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# GetControlVariant in a 68k program (ctlvar1): the variation code of a push button, a check box and a radio button made with NewControl, and
# of the check box of a dialog's item list. Runs in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, with a window system.
#
#   run.sh <scratch directory> [model]       M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/CTV1.result"
status=0
timeout -s KILL 120 "${DARLING:-darling}" shell /bin/sh -c "cd '/Volumes/SystemRoot$WORK' && DARLING_M68K_MODEL=${2:-68030} exec ./ctlvar1" </dev/null || status=$?
python3 -B -I - "$WORK/CTV1.result" $status <<'PY'
import struct, sys
try:
    data = open(sys.argv[1], "rb").read()
    got = struct.unpack(">4shhhh", data[:12])
except (OSError, struct.error) as e:
    print("FAIL: no result (%s), exit status %s" % (e, sys.argv[2]))
    sys.exit(1)
want = (b"CTV1", 0, 1, 2, 1)
print("PASS" if got == want and sys.argv[2] == "0" else "FAIL: got %r, want %r, exit status %s" % (got, want, sys.argv[2]))
sys.exit(0 if got == want and sys.argv[2] == "0" else 1)
PY

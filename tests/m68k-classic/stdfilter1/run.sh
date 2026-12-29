#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
#
# GetStdFilterProc in a 68k program (stdfilter1): the procedure it gives hits the default item for a Return key, leaves a letter alone, and works
# as the filter procedure of ModalDialog. Runs in the guest of an installed Darling that has ppc in DARLING_EMU_GUESTS, with a window system.
#
#   run.sh <scratch directory> [model]       M68K_TC_PREFIX  the m68k-elf binutils (default $HOME/opt/m68k-toolchain)
# Prints PASS (exit 0) or FAIL.
set -e
HERE=$(dirname "$(realpath "$0")")
WORK=$(realpath -m "${1:?usage: run.sh <scratch directory> [model]}")
mkdir -p "$WORK"
"$HERE/build.sh" "$WORK" > /dev/null
rm -f "$WORK/SFP1.result"
status=0
timeout -s KILL 120 "${DARLING:-darling}" shell /bin/sh -c "cd '/Volumes/SystemRoot$WORK' && DARLING_M68K_MODEL=${2:-68030} exec ./stdfilter1" </dev/null || status=$?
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

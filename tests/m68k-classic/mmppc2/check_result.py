#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the PowerPC-to-68k Mixed Mode fixture (mmppc2): usage check_result.py RESULT EXIT_STATUS. The PowerPC code a classic
68k program loaded must see the program's low memory (CurrentA5 is the program's A5; its store to ApplScratch is what 68k code reads back), run the
program's 68k routine through CallUniversalProc both from its bare address and from a descriptor 68k code made, and make with
NewRoutineDescriptor(kM68kISA) a routine descriptor (first word _MixedModeMagic) that 68k code calls with a JSR (Inside Macintosh: PowerPC System
Software, ch. 1 and 2). The routine returns x * 2 + 1 and counts its calls in an A5 global: three calls. Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "mmppc2.inc"))
path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != INC["RECORD_SIZE"]:
    bad.append("the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), INC["RECORD_SIZE"]))
else:
    (magic, stage, load_err, find_err, close_err, a5, a5_seen, scratch, cb_bare, cb_desc, upp68, uppppc, uppword, _, jsr,
     count) = struct.unpack(">4shhhhIIIIIIIHHII", data)
    if magic != b"MMP2":
        bad.append("bad magic %r" % magic)
    if load_err != 0 or find_err != 0:
        bad.append("GetDiskFragment returned %d, FindSymbol %d (stage %d)" % (load_err, find_err, stage))
    if stage != 9:
        bad.append("the program stopped at stage %d, not 9" % stage)
    if stage >= 5:
        if a5_seen != a5:
            bad.append("the PowerPC code read CurrentA5 as 0x%08x, the program's A5 is 0x%08x" % (a5_seen, a5))
        if scratch != INC["SCRATCH_VALUE"]:
            bad.append("ApplScratch holds 0x%08x after the PowerPC code stored 0x%08x there" % (scratch, INC["SCRATCH_VALUE"]))
    if stage >= 6 and cb_bare != INC["CB_X1"] * 2 + 1:
        bad.append("CallUniversalProc of the 68k routine's address gave 0x%x, not 0x%x" % (cb_bare, INC["CB_X1"] * 2 + 1))
    if stage >= 7 and cb_desc != INC["CB_X2"] * 2 + 1:
        bad.append("CallUniversalProc of 68k code's descriptor gave 0x%x, not 0x%x" % (cb_desc, INC["CB_X2"] * 2 + 1))
    if stage >= 7:
        if uppppc == 0 or uppword != INC["MIXED_MODE_MAGIC"]:
            bad.append("NewRoutineDescriptor(kM68kISA) from PowerPC code gave 0x%08x, first word 0x%04x (a routine descriptor expected)" % (uppppc, uppword))
        elif uppppc != upp68:
            bad.append("NewRoutineDescriptor(kM68kISA) from PowerPC code gave 0x%08x, 68k code got 0x%08x for the same arguments" % (uppppc, upp68))
    if stage >= 8 and jsr != INC["CB_X3"] * 2 + 1:
        bad.append("a JSR to PowerPC code's descriptor gave 0x%x, not 0x%x" % (jsr, INC["CB_X3"] * 2 + 1))
    if stage >= 9 and count != 3:
        bad.append("the 68k routine counted %d calls in its A5 global, not 3" % count)
    if stage >= 9 and close_err != 0:
        bad.append("CloseConnection returned %d" % close_err)
if bad:
    print("FAIL: mmppc2")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: mmppc2")

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the PowerPC routines and clock fixture (mmppc3): usage check_result.py RESULT EXIT_STATUS. A classic 68k
program's PowerPC code makes a PowerPC routine descriptor that 68k code and PowerPC code can call, routine pointers it gives the Time Manager
run (Inside Macintosh: PowerPC System Software, ch. 2; Processes, "Time Manager"), and a store to Ticks is the clock 68k code reads. Prints PASS or
FAIL lines and exits 0 or 1."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "mmppc3.inc"))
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
    (magic, stage, load_err, find_err, close_err, desc, descword, _, jsr, calldesc, fired, ticks) = struct.unpack(">4shhhhIHHIIII", data)
    if magic != b"MMP3":
        bad.append("bad magic %r" % magic)
    if load_err != 0 or find_err != 0:
        bad.append("GetDiskFragment returned %d, FindSymbol %d (stage %d)" % (load_err, find_err, stage))
    if stage != 10:
        bad.append("the program stopped at stage %d, not 10" % stage)
    if stage >= 4 and (desc == 0 or descword != INC["MIXED_MODE_MAGIC"]):
        bad.append("NewRoutineDescriptor(kPowerPCISA) from PowerPC code gave 0x%08x, first word 0x%04x (a routine descriptor expected)" % (desc, descword))
    if stage >= 6 and jsr != INC["TRIPLE_X"] * 3:
        bad.append("a JSR to PowerPC code's descriptor gave %d, not %d" % (jsr, INC["TRIPLE_X"] * 3))
    if stage >= 7 and calldesc != INC["TRIPLE_X"] * 3:
        bad.append("CallUniversalProc of the descriptor gave %d, not %d" % (calldesc, INC["TRIPLE_X"] * 3))
    if stage >= 8 and fired != 3:
        bad.append("Fired() is %d, not 3 (1: the task with the bare vector ran, 2: the task with the descriptor)" % fired)
    if stage >= 9 and not INC["TICKS_SET"] <= ticks < INC["TICKS_SET"] + 600:
        bad.append("68k code read Ticks as %d after PowerPC code set it to %d" % (ticks, INC["TICKS_SET"]))
    if stage >= 10 and close_err != 0:
        bad.append("CloseConnection returned %d" % close_err)
if bad:
    print("FAIL: mmppc3")
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: mmppc3")

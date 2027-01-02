#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the 68k-to-PowerPC Mixed Mode fixture (mmppc1): usage check_result.py RESULT EXIT_STATUS [24|32|ppcfile]. With 32-bit
addressing the program loads its PowerPC fragment (GetDiskFragment), finds three transition vectors (FindSymbol, kTVectorCFragSymbol), makes
descriptors over them with NewRoutineDescriptor(kPowerPCISA) (a record with ISA 1; the same arguments give the same descriptor), and calls them by
a JSR to the descriptor: Combine(a, b) = a * 16 + b with a Pascal and a C frame, Bump three times, GetCount with a 4-byte and a 2-byte Pascal
result, and reads the counter through MMCounter, a direct data area export (class kTOCCFragSymbol, 3) (Inside Macintosh: PowerPC System Software,
Mixed Mode Manager and Code Fragment Manager; Mac OS Runtime Architectures, Table 8-3). With 24-bit addressing the load is refused
with cfragArchitectureErr (-2823) and nothing else runs. Prints PASS or FAIL lines and exits 0 or 1."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(os.path.dirname(os.path.abspath(__file__)), "mmppc1.inc"))
path, rc = sys.argv[1], int(sys.argv[2])
mode = sys.argv[3] if len(sys.argv) > 3 else "32"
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
    (magic, stage, spec_err, load_err, find_err, sym_class, close_err, cid, tv, upp_cp, upp_again, upp_cc, pascal, c, count, count16,
     isa, counter, toc_class, _) = struct.unpack(">4shhhhhhIIIIIIIIHHIHH", data)
    if magic != b"MMP1":
        bad.append("bad magic %r" % magic)
    if spec_err != 0:
        bad.append("FSMakeFSSpec of the application's own file returned %d" % spec_err)
    if mode == "24":
        if load_err != -2823:
            bad.append("GetDiskFragment of a PowerPC container with 24-bit addressing returned %d, not cfragArchitectureErr (-2823)" % load_err)
        if stage != 2:
            bad.append("the program went on to stage %d after the load (2 expected)" % stage)
    else:
        start = INC["PPC_COUNT_START"]
        if load_err != 0:
            bad.append("GetDiskFragment of the PowerPC container returned %d, not noErr (stage %d)" % (load_err, stage))
        if stage != 9:
            bad.append("the program stopped at stage %d, not 9" % stage)
        if load_err == 0:
            if cid == 0:
                bad.append("the connection ID is 0")
            if find_err != 0 or sym_class != INC["K_TVECTOR_CLASS"] or tv == 0:
                bad.append("FindSymbol: results or-ed %d, class %d, vector 0x%08x (noErr, kTVectorCFragSymbol and a vector expected)" % (find_err, sym_class, tv))
        if stage >= 5:
            if upp_cp == 0 or upp_cc == 0 or upp_cp == upp_cc:
                bad.append("the Pascal and C descriptors of Combine are 0x%08x and 0x%08x (two descriptors expected)" % (upp_cp, upp_cc))
            if upp_again != upp_cp:
                bad.append("NewRoutineDescriptor with the same arguments gave 0x%08x, not the first descriptor 0x%08x" % (upp_again, upp_cp))
            if isa != INC["K_POWERPC_ISA"]:
                bad.append("the descriptor's record has the ISA %d, not kPowerPCISA" % isa)
            want = (INC["COMBINE_A"] << 4) + INC["COMBINE_B"]
            if pascal != want:
                bad.append("Combine through the Pascal descriptor gave 0x%x, not 0x%x" % (pascal, want))
            want = (INC["COMBINE_C_A"] << 4) + INC["COMBINE_C_B"]
            if c != want:
                bad.append("Combine through the C descriptor gave 0x%x, not 0x%x" % (c, want))
            want = start + INC["BUMPS"]
            if count != want:
                bad.append("GetCount after %d calls of Bump gave 0x%x, not 0x%x" % (INC["BUMPS"], count, want))
            if count16 != want & 0xFFFF:
                bad.append("GetCount through a descriptor with a 2-byte result gave 0x%x, not 0x%x" % (count16, want & 0xFFFF))
            if toc_class != INC["K_TOC_CLASS"] or counter != want:
                bad.append("MMCounter: class %d and 0x%x through its address (kTOCCFragSymbol and 0x%x expected)" % (toc_class, counter, want))
        if close_err != 0:
            bad.append("CloseConnection returned %d" % close_err)
if bad:
    print("FAIL: mmppc1" + {"24": " (24-bit)", "ppcfile": " (PowerPC data fork)"}.get(mode, ""))
    for line in bad:
        print("  " + line)
    sys.exit(1)
print("PASS: mmppc1" + {"24": " (24-bit)", "ppcfile": " (PowerPC data fork)"}.get(mode, ""))

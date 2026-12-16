#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the carbon1 fixture: usage check_result.py RESULT EXIT_STATUS RUN_LOG. Prints PASS or FAIL lines and exits 0 or 1.

The expected values come from the documented behaviour of each call (Inside Macintosh: Interapplication Communication, the Apple Event
Manager; Files, the Alias Manager and the Folder Manager; More Macintosh Toolbox, the List Manager and the Resource Manager; Macintosh Toolbox
Essentials, the Dialog Manager)."""
import struct
import sys

path, rc, log = sys.argv[1], int(sys.argv[2]), sys.argv[3]
COUNT = 60
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
    try:
        for line in open(log, errors="replace"):
            if "LaunchCFMApp" in line or "trap" in line:
                bad.append(line.strip())
    except OSError:
        pass
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 4 + 2 * COUNT:
    bad.append("the result record is %d bytes, not %d (the application did not reach its end)" % (len(data), 4 + 2 * COUNT))
else:
    magic = data[:4]
    w = struct.unpack(">%dh" % COUNT, data[4:])
    u = struct.unpack(">%dH" % COUNT, data[4:])
    if magic != b"CRB1":
        bad.append("bad magic %r" % magic)

    def want(name, slot, value, signed=True):
        got = (w if signed else u)[slot]
        if got != value:
            bad.append("%s: %d (0x%04X), expected %d" % (name, got, got & 0xFFFF, value))

    # Apple Event Manager
    want("AECreateList (record)", 0, 0)
    want("AEPutParamPtr", 1, 0)
    want("AEGetParamPtr", 2, 0)
    want("AEGetParamPtr value (high)", 3, 0x1234)
    want("AEGetParamPtr value (low)", 4, 0x5678)
    want("AEGetParamPtr size", 5, 4)
    want("AEGetParamPtr type (high)", 6, 0x6C6F, False)
    want("AEGetParamPtr type (low)", 7, 0x6E67, False)
    want("AECountItems", 8, 0)
    want("AECountItems count", 9, 1)
    want("AEDeleteParam", 10, 0)
    want("AEGetParamPtr after the delete (errAEDescNotFound)", 11, -1701)
    want("AEDisposeDesc", 12, 0)
    want("AECreateList (list)", 13, 0)
    want("AEPutPtr", 14, 0)
    want("AEGetNthPtr", 15, 0)
    want("AEGetNthPtr value (low)", 16, 0x5678)
    want("AECreateDesc", 17, 0)
    # Alias Manager
    want("FSMakeFSSpec of the application", 20, 0)
    want("NewAlias", 21, 0)
    want("ResolveAlias", 22, 0)
    want("ResolveAlias name length", 23, 7)
    want("ResolveAlias wasChanged", 24, 0)
    # Folder Manager
    want("FindFolder", 25, 0)
    want("FindFolder directory", 26, 1)
    if w[55] == 0:
        bad.append("FindFolder for a volume that does not exist gave noErr")
    # Dialog Manager preloading calls
    want("CouldAlert/FreeAlert/CouldDialog/FreeDialog leave the stack alone", 27, 1)
    # colour conversions of pure red (hue 0, full saturation and value; HSL lightness is half)
    want("RGB2HSV hue", 28, 0)
    want("RGB2HSV saturation", 29, -1)
    want("RGB2HSV value", 30, -1)
    want("HSV2RGB red", 31, -1)
    want("HSV2RGB green", 32, 0)
    want("HSV2RGB blue", 33, 0)
    want("RGB2HSL hue", 34, 0)
    want("RGB2HSL saturation", 35, -1)
    if abs(u[36] - 0x8000) > 1:
        bad.append("RGB2HSL lightness: 0x%04X, expected 0x8000 (+-1)" % u[36])
    # the lightness 0x8000 is a hair above one half, so the conversion back may come out one short of full intensity
    if u[37] not in (0xFFFE, 0xFFFF):
        bad.append("HSL2RGB red: 0x%04X, expected 0xFFFF (or 0xFFFE)" % u[37])
    want("HSL2RGB green", 38, 0)
    want("HSL2RGB blue", 39, 0)
    # Resource Manager FSp calls
    want("FSMakeFSSpec of a missing file (fnfErr)", 40, -43)
    if w[41] <= 0:
        bad.append("FSpOpenResFile gave the reference number %d" % w[41])
    want("ResError after FSpOpenResFile", 42, 0)
    if w[43] <= 0:
        bad.append("HOpenResFile gave the reference number %d" % w[43])
    # List Manager
    want("NewWindow gave a window", 44, 1)
    want("LNew gave a list", 45, 1)
    want("LAddRow", 46, 0)
    want("LGetCell length", 47, 3)
    want("LGetCell first byte", 48, ord("x"))
    want("LGetCell third byte", 49, ord("z"))
    want("LGetCell of a cell with no data (length)", 54, 0)
    # PinRect: a point below the rectangle goes to its bottom edge (the last row inside it)
    want("PinRect v", 50, 99)
    want("PinRect h", 51, 50)
    # ReadDateTime: seconds since 1904: after 2020 (3.6e9, above 0xD693...) and before 2100
    want("ReadDateTime", 52, 0)
    if not (0xD600 <= u[53] <= 0xFFFF or u[53] < 0x0100):  # 32 bits: 0xD6xx0000 is 2019
        bad.append("ReadDateTime seconds (high word) 0x%04X" % u[53])
if bad:
    print("FAIL: carbon1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: carbon1")

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result records of the floppy1 fixture: usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines and exits 0 or 1.
The answers are those of Inside Macintosh volume II, "The Disk Driver", and technical note DV17 for the disks that disks.py makes."""
import struct
import sys

from disks import data_of, tags_of

SIZE = 44
NONE = 0xEEEEEEEE  # what the fixture fills the buffers with
path, rc = sys.argv[1], int(sys.argv[2])


def long_at(data):
    return struct.unpack(">L", data[:4])[0]


def read(what, result=0, actual=512, position=None, first=None, last=None, tags=None, own=None):
    return ("read", what, result, actual, position, first, last, tags, own)


def good(what, block, count=1, copy=0, gcr=True, own=None):
    last = block + count - 1
    return read(what, 0, 512 * count, (block + count) * 512, long_at(data_of(block, copy)), long_at(data_of(last, copy)),
                long_at(tags_of(last, copy)) if gcr else NONE, own)


def call(what, result, param=b"", mask=None):
    return ("call", what, result, param, mask)


def tag_buffer(*blocks):
    return [long_at(tags_of(b)) for b in blocks]


def drive_status(track, there, drive, two_sided, errors):
    # DrvSts; qLink (6 to 9) is an address
    return struct.pack(">HBbbB4sHHhHBBH", track, 0x80 if there else 0, 2 if there else 0, 1, 0xFF, b"", 0, drive, -5, 0, two_sided, 0xFF, errors)


STATUS_MASK = b"\xff" * 6 + b"\0" * 4 + b"\xff" * 12

EXPECTED = [
    call("OpenDriver('.Sony')", 0, struct.pack(">h", -5)),
    call("SetTagBuffer", 0),
    good("three good blocks", 48, 3, own=tag_buffer(48, 49, 50)),
    good("the block at the mark", 51, own=tag_buffer(51)),
    good("a block before the mark", 50, own=tag_buffer(50)),
    call("SetTagBuffer(NIL)", 0),
    read("a bad data checksum", -72, 0, 97 * 512, long_at(data_of(97)), tags=long_at(tags_of(97))),
    read("a missing sector", -81, 0, 98 * 512, NONE, tags=NONE),
    # the copies are half a revolution apart, and the head comes from sector 1, which lies before the first one
    good("a doubled sector", 99, copy=1),
    good("the doubled sector again", 99, copy=2),
    read("an address field without a data field", -71, 0, 101 * 512, NONE, tags=NONE),
    good("a bad copy and a good one", 102, copy=2),
    read("a good, a bad and a missing block", -72, 512, 97 * 512, long_at(data_of(96)), tags=long_at(tags_of(97))),
    read("a track on which nothing is recorded", -66, 0, 120 * 512, NONE),
    read("a track with another track's addresses", -80, 0, 144 * 512, NONE),
    read("a damaged address field", -69, 0, 172 * 512, NONE),
    read("past the end", -50, 0, None, NONE),
    good("the last block", 1599),
    read("100 bytes", -50, 0, None, NONE),
    read("drive 3", -56, 0, None, NONE),
    read("a write", -44, 0, None),
    # soft errors: blocks 97, 101 and 97 again
    call("DriveStatus", 0, drive_status(79, True, 1, 0xFF, 3), STATUS_MASK),
    call("Return Format List", 0, struct.pack(">HLBBHLBBH", 4, 800, 0x81, 10, 80, 1600, 0xC2, 10, 80)),
    call("KillIO", -1),
    call("Verify Disk", -72),
    call("Format Disk", -44),
    call("Return Drive Info", 0, struct.pack(">L", 4)),
    call("an unknown control code", -17),
    call("CloseDriver", 0),
    read("the driver's prime routine", 0, 512, 51 * 512, long_at(data_of(50)), tags=long_at(tags_of(50))),
    good("the 1440K disk", 40, gcr=False),
    call("Verify Disk of the 1440K disk", 0),
    call("DriveStatus of drive 2", 0, drive_status(79, True, 2, 0xFF, 0), STATUS_MASK),
    call("MountVol of drive 1", -55),
    call("MountVol of drive 3", -56),
    call("PBHGetVInfo of drive 1", 0, struct.pack(">hh", 1, -5)),
    call("PBHGetVInfo of drive 2", 0, struct.pack(">hh", 2, -5)),
    # flags (locked, a disk that was accessed, double-sided), qType, dQDrive, dQRefNum, dQFSID, dQDrvSz
    call("the drive queue element of drive 1", 0, struct.pack(">BBBBHHhHH", 0x80, 2, 0, 0x80, 0, 1, -5, 0, 1600)),
    call("the drive queue element of drive 2", 0, struct.pack(">BBBBHHhHH", 0x80, 2, 0, 0x80, 0, 2, -5, 0, 2880)),
    call("no drive queue element for drive 3", -1),
    call("SetVol to drive 1", 0),
    call("PBHGetVInfo of the default volume", 0, struct.pack(">hh", 1, -5)),
    call("SetVol to the first volume", 0),
    # The File Manager cannot take a volume away in the PowerPC slice, which has no DiskArbitration: the disk stays, as one that is in use does.
    # check_floppy.c ejects one.
    call("Eject of drive 2", -17),
    good("drive 2 after it", 40, gcr=False),
    good("drive 1 after all that", 48),
]

bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != SIZE * len(EXPECTED):
    bad.append("the result is %d bytes, not %d records of %d (the application did not reach its end)" % (len(data), len(EXPECTED), SIZE))
for i, expected in enumerate(EXPECTED[:len(data) // SIZE]):
    record = data[i * SIZE:(i + 1) * SIZE]
    result, actual, position, first, last, tags = struct.unpack(">hLLLLL", record[:22])
    param = record[22:]
    what = expected[1]
    if result != expected[2]:
        bad.append("%s: result %d, not %d" % (what, result, expected[2]))
    if expected[0] == "call":
        want, mask = expected[3], expected[4] or b"\xff" * len(expected[3])
        if any((a ^ b) & m for a, b, m in zip(param, want, mask)):
            bad.append("%s: csParam %s, not %s" % (what, param[:len(want)].hex(" "), want.hex(" ")))
        continue
    for name, got, want in zip(("ioActCount", "ioPosOffset", "first bytes", "last block", "tags"), (actual, position, first, last, tags), expected[3:8]):
        if want is not None and got != want:
            bad.append("%s: %s 0x%x, not 0x%x" % (what, name, got, want))
    own = expected[8]
    if own is not None and list(struct.unpack(">%dL" % len(own), param[:4 * len(own)])) != own:
        bad.append("%s: the tag buffer holds %s, not %s" % (what, param[:4 * len(own)].hex(" "), struct.pack(">%dL" % len(own), *own).hex(" ")))
if bad:
    print("FAIL: floppy1")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: floppy1")

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""The two disks of the floppy1 fixture: disks.py OUTDIR writes FLOPPY1.moof (800K, with damaged tracks) and FLOPPY2.moof (1440K)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "common"))
sys.dont_write_bytecode = True
import mkfloppy  # noqa: E402
from mkfloppy import GCR_800K, MFM_1440K, Sector  # noqa: E402


def data_of(block, copy=0):
    """Ordinary data: the block's number and which copy of the sector this is, all through the sector."""
    return struct.pack(">HH", copy, block) * 128


def tags_of(block, copy=0):
    return struct.pack(">HH", 0x7A00 + copy, block) * 3


def tracks(kind, volume):
    def ordinary(cylinder, side):
        count = mkfloppy.sectors_of(kind, cylinder)
        first = sum(2 * mkfloppy.sectors_of(kind, c) for c in range(cylinder)) + side * count
        base = 1 if kind == MFM_1440K else 0
        # every other sector, as a disk is formatted
        for n in [*range(0, count, 2), *range(1, count, 2)]:
            yield n, first + n, Sector(cylinder, side, n + base, volume.get(first + n, data_of(first + n)), tags_of(first + n))

    def track(cylinder, side):
        sectors = {n: s for n, _, s in ordinary(cylinder, side)}
        if kind == GCR_800K and side == 0:
            if cylinder == 4:  # blocks 96 to 107
                sectors[1].bad_data = True
                del sectors[2]
                sectors[3] = Sector(4, 0, 3, data_of(99, 1), tags_of(99, 1))
                sectors[5].no_data = True
                sectors[6] = Sector(4, 0, 6, data_of(102, 1), tags_of(102, 1), bad_data=True)
                return [*sectors.values(), Sector(4, 0, 3, data_of(99, 2), tags_of(99, 2)), Sector(4, 0, 6, data_of(102, 2), tags_of(102, 2))]
            if cylinder == 5:  # blocks 120 to 131
                return None
            if cylinder == 6:  # blocks 144 to 155
                for s in sectors.values():
                    s.cylinder = 7
            if cylinder == 7:  # blocks 168 to 179
                sectors[4].bad_address = True
        return list(sectors.values())
    return track


if __name__ == "__main__":
    for name, kind in (("FLOPPY1", GCR_800K), ("FLOPPY2", MFM_1440K)):
        with open(os.path.join(sys.argv[1], name + ".moof"), "wb") as f:
            f.write(mkfloppy.image(kind, tracks(kind, mkfloppy.empty_mfs(name.encode()))))

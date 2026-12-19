#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""mkappledouble.py RSRC OUT TYPE CREATOR: writes an AppleDouble file (RFC 1740) with the Finder information TYPE CREATOR and the resource fork in RSRC, as an
archive tool leaves of a file with a resource fork and no data fork."""
import struct
import sys

rsrc = open(sys.argv[1], "rb").read()
finfo = sys.argv[3].encode("mac_roman") + sys.argv[4].encode("mac_roman") + bytes(24)
head = struct.pack(">IIxxxxxxxxxxxxxxxxH", 0x00051607, 0x00020000, 2)
head += struct.pack(">III", 9, 26 + 24, 32) + struct.pack(">III", 2, 26 + 24 + 32, len(rsrc))
open(sys.argv[2], "wb").write(head + finfo + rsrc)

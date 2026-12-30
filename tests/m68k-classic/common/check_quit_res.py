#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Looks at the resource file a quit fixture left: check_quit_res.py FILE exit|return|crash STATUS.

A program that quits has its resource files closed, which writes the resource it added, with the bytes its handle held last; a
program that crashes has nothing written."""
import os
import struct
import sys

path, ending, status = sys.argv[1], sys.argv[2], int(sys.argv[3])


def resources(fork):
    data_at, map_at = struct.unpack(">II", fork[:8])
    types = map_at + struct.unpack(">H", fork[map_at + 24:map_at + 26])[0]
    found = {}
    for i in range((struct.unpack(">H", fork[types:types + 2])[0] + 1) & 0xFFFF):
        kind, count, refs = struct.unpack(">4sHH", fork[types + 2 + 8 * i:types + 10 + 8 * i])
        for j in range(count + 1):
            at = types + refs + 12 * j
            number = struct.unpack(">h", fork[at:at + 2])[0]
            offset = data_at + int.from_bytes(fork[at + 5:at + 8], "big")
            length = struct.unpack(">I", fork[offset:offset + 4])[0]
            found[(kind, number)] = fork[offset + 4:offset + 4 + length]
    return found


try:
    fork = os.getxattr(path, "user.com.apple.ResourceFork")
except OSError as error:
    sys.exit("no resource fork: %s" % error)
got = resources(fork)
want = {} if ending == "crash" else {(b"TST1", 128): bytes.fromhex("12345678")}
if got != want:
    sys.exit("%s: the file holds %r, not %r" % (ending, got, want))
if (status == 0) == (ending == "crash"):
    sys.exit("%s: LaunchCFMApp exited with status %d" % (ending, status))

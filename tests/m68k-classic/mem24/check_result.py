#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Checks the result record of the 24-bit heap fixture (mem24): usage check_result.py RESULT EXIT_STATUS. Prints PASS or FAIL lines
and exits 0 or 1. The flag byte of a master pointer: bit 7 locked, bit 6 purgeable, bit 5 resource (Inside Macintosh volume II, "The
Memory Manager", Master Pointers; Inside Macintosh: Memory, HGetState)."""
import struct
import sys

path, rc = sys.argv[1], int(sys.argv[2])
bad = []
if rc != 0:
    bad.append("the launcher exited with status %d (ExitToShell must end the process with 0)" % rc)
try:
    data = open(path, "rb").read()
except OSError:
    data = b""
if len(data) != 52:
    bad.append("the result record is %d bytes, not 52 (the application did not reach its end)" % len(data))
else:
    (magic, h_high, master_lock, hstate_lock, hstate_bset, hstate_bclr, purged_nil, purged_state, locked_kept, deref, blockmove, strip,
     res_data, res_state, res_size, grow, free_ok, ptrsize, empty_mem_err, _) = struct.unpack(">4s8H4I2HI4H", data)
    if magic != b"MM24":
        bad.append("bad magic %r" % magic)
    if h_high >= 0x0100:
        bad.append("a new handle is at 0x%04x.... : not below 16 MiB" % h_high)
    if master_lock != 0x80:
        bad.append("the high byte of the master pointer after HLock is 0x%02x, not 0x80 (the lock bit)" % master_lock)
    if hstate_lock != 0x80:
        bad.append("HGetState after HLock is 0x%02x, not 0x80" % hstate_lock)
    if hstate_bset != 0xC0:
        bad.append("HGetState after BSET #6 on the master pointer is 0x%02x, not 0xC0 (locked and purgeable)" % hstate_bset)
    if hstate_bclr != 0x40:
        bad.append("HGetState after BCLR #7 on the master pointer is 0x%02x, not 0x40 (purgeable)" % hstate_bclr)
    if purged_nil != 1:
        bad.append("the Memory Manager did not purge the purgeable handle for a request that needs its room (master pointer not NIL)")
    if purged_state != 0x40:
        bad.append("HGetState of the purged handle is 0x%02x, not 0x40 (its purgeable bit stays)" % purged_state)
    if locked_kept != 1:
        bad.append("a locked purgeable handle was purged")
    if deref != 0x12345678:
        bad.append("a long stored and read back through a pointer with flags is 0x%08x, not 0x12345678" % deref)
    if blockmove != 0x12345678:
        bad.append("BlockMove from a pointer with a flag byte copied 0x%08x, not 0x12345678" % blockmove)
    if strip != 0x00123456:
        bad.append("StripAddress(0xFF123456) is 0x%08x, not 0x00123456" % strip)
    if res_data != 0x52535243:
        bad.append("the first long of the resource read through its handle is 0x%08x, not 'RSRC'" % res_data)
    if res_state != 0x20:
        bad.append("HGetState of a resource handle has 0x%02x of the resource bit, not 0x20" % res_state)
    if res_size != 8:
        bad.append("GetHandleSize of the resource handle is %d, not 8" % res_size)
    if grow != 0x12345678:
        bad.append("SetHandleSize did not keep the contents (first long 0x%08x)" % grow)
    if free_ok != 1:
        bad.append("FreeMem is not positive")
    if empty_mem_err != 0:
        bad.append("MemErr after Get1Resource with SetResLoad(false) is 0x%04x, not 0" % empty_mem_err)
    if ptrsize != 16:
        bad.append("GetPtrSize of a 16-byte pointer is %d" % ptrsize)
if bad:
    print("FAIL: mem24")
    for b in bad:
        print("  " + b)
    sys.exit(1)
print("PASS: mem24")

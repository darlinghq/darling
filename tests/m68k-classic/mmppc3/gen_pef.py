#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes the data fork of the PowerPC routines and clock fixture (mmppc3): DATA_OFFSET bytes that are not a PEF header (so the launcher
takes the file for a classic application), then a PowerPC PEF container, hand-assembled as mmppc2/gen_pef.py does (see it for the sources), that
imports NewRoutineDescriptor, CallUniversalProc, InsTime and PrimeTime from InterfaceLib.

usage: gen_pef.py OUTFILE

  section 0  code:   Triple(x): returns 3x
                     MakeDesc(): NewRoutineDescriptor(&Triple's vector, PI_C_LONG_LONG, kPowerPCISA)
                     CallDesc(desc, x): CallUniversalProc(desc, PI_C_LONG_LONG, x)
                     Fire(task): sets the long after the Time Manager task record (the routine of both tasks)
                     Arm(): InsTime and PrimeTime of task 1 (tmAddr the bare vector of Fire) and task 2 (tmAddr a PowerPC descriptor of it)
                     Fired(): task 1's flag plus twice task 2's
                     SetTicks(v): stores v in Ticks
  section 1  data:   the transition vectors, the import slots, the two tasks of 32 bytes
  section 2  loader
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(HERE, "mmppc3.inc"))


def d_form(op, rt, ra, d):
    return (op << 26) | (rt << 21) | (ra << 16) | (d & 0xFFFF)


def lwz(rt, d, ra):
    return d_form(32, rt, ra, d)


def stw(rs, d, ra):
    return d_form(36, rs, ra, d)


def stwu(rs, d, ra):
    return d_form(37, rs, ra, d)


def addi(rt, ra, v):
    return d_form(14, rt, ra, v)


def lis(rt, v):
    return d_form(15, rt, 0, v)


def ori(ra, rs, v):
    return d_form(24, rs, ra, v)


def mr(ra, rs):
    return (31 << 26) | (rs << 21) | (ra << 16) | (rs << 11) | (444 << 1)


MFLR_R0, MTLR_R0, MTCTR_R0, BCTRL, BLR = 0x7C0802A6, 0x7C0803A6, 0x7C0903A6, 0x4E800421, 0x4E800020
FRAME = 64
TOC_SAVE = 20  # the linkage area's TOC slot

ROUTINE_NAMES = (b"MMTriple", b"MMMakeDesc", b"MMCallDesc", b"MMFire", b"MMArm", b"MMFired", b"MMSetTicks")
IMPORTS = (b"NewRoutineDescriptor", b"CallUniversalProc", b"InsTime", b"PrimeTime")
TV_AT = 0                        # the transition vectors at the start of the data section
SLOT_AT = TV_AT + 8 * len(ROUTINE_NAMES)  # then the import slots, one long each
TASK_AT = SLOT_AT + 4 * len(IMPORTS)      # then the two tasks
TASK_SIZE = 32
FLAG_AT = 24                     # in the task's space, after the TMTask record (22 bytes)
FIRE = 3                         # the index of MMFire
TM_ADDR = 6                      # tmAddr in a TMTask: after qLink and qType


def frame(body):
    """A routine that calls imports: saves the link register and r31, and r2 around the calls"""
    return ([MFLR_R0, stw(0, 8, 1), stwu(1, -FRAME, 1), stw(2, TOC_SAVE, 1)] + body
            + [addi(1, 1, FRAME), lwz(0, 8, 1), MTLR_R0, BLR])


def call(slot):
    """The cross-fragment call of the import in slot: r2 is restored after it"""
    return [lwz(12, SLOT_AT + 4 * slot, 2), lwz(0, 0, 12), lwz(2, 4, 12), MTCTR_R0, BCTRL, lwz(2, TOC_SAVE, 1)]


def pi_words(reg, value):
    return [lis(reg, value >> 16), ori(reg, reg, value & 0xFFFF)]


def code():
    pi = INC["PI_C_LONG_LONG"]
    triple = [d_form(7, 3, 3, 3), BLR]  # mulli r3,r3,3
    makedesc = frame([addi(3, 2, TV_AT + 0)] + pi_words(4, pi) + [addi(5, 0, INC["K_POWERPC_ISA"])] + call(0))
    calldesc = frame([mr(5, 4)] + pi_words(4, pi) + call(1))
    fire = [addi(0, 0, 1), stw(0, FLAG_AT, 3), BLR]
    arm = []
    # task 2's tmAddr: a PowerPC descriptor of Fire; task 1's: the bare transition vector
    arm += [addi(3, 2, TV_AT + 8 * FIRE)] + pi_words(4, pi) + [addi(5, 0, INC["K_POWERPC_ISA"])] + call(0)
    arm += [stw(3, TASK_AT + TASK_SIZE + TM_ADDR, 2), addi(3, 2, TV_AT + 8 * FIRE), stw(3, TASK_AT + TM_ADDR, 2)]
    for task in (0, 1):
        arm += [addi(3, 2, TASK_AT + TASK_SIZE * task)] + call(2)
        arm += [addi(3, 2, TASK_AT + TASK_SIZE * task), addi(4, 0, 20)] + call(3)
    arm = frame(arm)
    fired = [lwz(3, TASK_AT + FLAG_AT, 2), lwz(4, TASK_AT + TASK_SIZE + FLAG_AT, 2),
             (31 << 26) | (4 << 21) | (4 << 16) | (4 << 11) | (266 << 1),  # add r4,r4,r4
             (31 << 26) | (3 << 21) | (3 << 16) | (4 << 11) | (266 << 1),  # add r3,r3,r4
             BLR]
    setticks = [stw(3, INC["TICKS"], 0), BLR]
    words, offsets = [], []
    for routine in (triple, makedesc, calldesc, fire, arm, fired, setticks):
        offsets.append(4 * len(words))
        words += routine
    return b"".join(struct.pack(">I", w) for w in words), offsets


SYMBOL_CLASS_TVECT = 2
PEF_CODE, PEF_UNPACKED_DATA, PEF_LOADER = 0, 1, 4
SHARE_PROCESS, SHARE_GLOBAL = 1, 4
RELOC_TVECTOR8 = 0x23 << 9
RELOC_IMPORT_RUN = 0x25 << 9


def hash_word(name):
    """RT chapter 8, the export hash word: a pseudo-rotating accumulator (a signed 32-bit value), the name's length in the upper half."""
    acc = 0
    for c in name:
        high = (acc >> 16) | (0xFFFF0000 if acc & 0x80000000 else 0)
        acc = (((acc << 1) - high) ^ c) & 0xFFFFFFFF
    return (len(name) << 16) | ((acc ^ (acc >> 16)) & 0xFFFF)


def container():
    code_bytes, offsets = code()
    data = b"".join(struct.pack(">II", off, 0) for off in offsets) + bytes(4 * len(IMPORTS) + 2 * TASK_SIZE)
    relocs = struct.pack(">HH", RELOC_TVECTOR8 | (len(ROUTINE_NAMES) - 1), RELOC_IMPORT_RUN | (len(IMPORTS) - 1))
    # the names of the imported library and symbols end with a zero byte; an export's name has its length in its hash key (RT chapter 8)
    names = [name + b"\0" for name in [b"InterfaceLib"] + list(IMPORTS)] + list(ROUTINE_NAMES)
    name_at, at = {}, 0
    for name in names:
        name_at[name.rstrip(b"\0")] = at
        at += len(name)
    strings = b"".join(names)
    strings += bytes((-len(strings)) % 4)
    libs_at = 56
    syms_at = libs_at + 24
    rh_at = syms_at + 4 * len(IMPORTS)
    reloc_at = rh_at + 12
    strings_at = reloc_at + len(relocs)
    hash_at = strings_at + len(strings)
    hdr = struct.pack(">iIiIiIIIIIIIII",
                      -1, 0, -1, 0, -1, 0,      # no main, init or term
                      1, len(IMPORTS),          # one imported library, its symbols
                      1, reloc_at,              # one relocation header
                      strings_at, hash_at,
                      0,                        # hash table power 0: one slot
                      len(ROUTINE_NAMES))
    lib = struct.pack(">IIIIIBBH", name_at[b"InterfaceLib"], 0, 0, len(IMPORTS), 0, 0, 0, 0)
    syms = b"".join(struct.pack(">I", (SYMBOL_CLASS_TVECT << 24) | name_at[n]) for n in IMPORTS)
    rh = struct.pack(">HHII", 1, 0, len(relocs) // 2, 0)
    hash_table = struct.pack(">I", (len(ROUTINE_NAMES) << 18) | 0)
    keys = b"".join(struct.pack(">I", hash_word(n)) for n in ROUTINE_NAMES)
    exports = b"".join(struct.pack(">IIh", (SYMBOL_CLASS_TVECT << 24) | name_at[n], TV_AT + 8 * i, 1) for i, n in enumerate(ROUTINE_NAMES))
    loader = hdr + lib + syms + rh + relocs + strings + hash_table + keys + exports
    assert len(hdr) == 56 and len(lib) == 24

    code_at = 40 + 3 * 28
    code_at += (-code_at) % 16
    data_at = code_at + len(code_bytes)
    loader_at = data_at + len(data)

    def section(kind, share, total, unpacked, packed, at):
        return struct.pack(">iIIIIIBBBB", -1, 0, total, unpacked, packed, at, kind, share, 2, 0)

    blob = b"Joy!peffpwpc" + struct.pack(">IIIIIHHI", 1, 0, 0, 0, 0, 3, 2, 0)
    blob += section(PEF_CODE, SHARE_GLOBAL, len(code_bytes), len(code_bytes), len(code_bytes), code_at)
    blob += section(PEF_UNPACKED_DATA, SHARE_PROCESS, len(data), len(data), len(data), data_at)
    blob += section(PEF_LOADER, SHARE_GLOBAL, 0, 0, len(loader), loader_at)
    blob += bytes(code_at - len(blob)) + code_bytes + data + loader
    return blob


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    offset = INC["DATA_OFFSET"]
    lead = b"mmppc3: a classic application whose data fork holds a PowerPC fragment"
    lead = lead[:offset].ljust(offset, b"\0")
    with open(argv[1], "wb") as f:
        f.write(lead + container())


if __name__ == "__main__":
    main(sys.argv)

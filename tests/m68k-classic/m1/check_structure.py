#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Host-side structural check of the M1 fixture's resource fork (no emulator involved).

usage: check_structure.py M1.rsrc            check the file, print "structure ok" or fail with a message
       check_structure.py --expected-result M1.rsrc   print the bytes the app must write, as one hex string

The resource fork format is parsed here independently of Darling's Resource Manager and of Rez: Inside Macintosh:
More Macintosh Toolbox, "Resource Manager", "Format of a Resource File" (a 16-byte header, the data, the map with
a type list and reference lists). The segment rules are Inside Macintosh: Processes, Segment Manager, "The Jump
Table" (figures 7-2 to 7-4 and the segment header paragraph).

What it proves, from the file alone and without reading m1.inc (the rules below are written out here so that a
wrong constant in the assembly cannot make both sides agree): CODE 0..3, STR 128 and SIZE -1 exist and nothing else;
the CODE 0 header is consistent with its jump table; every jump table entry is the unloaded form (offset,
MOVE.W #n,-(SP), _LoadSeg) naming a segment, and the routine it names, at 4 + offset (the offset counts from the
first byte after the segment's 4-byte header, as Executor's C_LoadSeg and Retro68's linker both do), starts with
the instruction that segment's routine starts with; each segment's own header (first entry offset, entry count)
matches the table; segment 1 calls segment 2 and segment 2 calls segment 3 through the right entries; SIZE flags
are exactly is32BitCompatible; STR 128 is the string the result record expects. It runs no 68k code: what the
routines do is left to the run half of the test (the app under Launch68kApp, plan row L5).
"""
import struct
import sys

LOAD_SEG = 0xA9F0
MOVE_W_IMM_PREDEC_SP = 0x3F3C
JSR_D16_A5 = 0x4EAD
SIZE_FLAGS = 0x0080  # is32BitCompatible, as classic_world.c reads it, and nothing else
HEADER = 4  # bytes of a near segment's header: first entry offset (2), entry count (2)
BELOW_A5 = 168  # the fixture's globals: the lowest is a 128-byte parameter block at -168(A5)
JT_ENTRIES = 3
# The first instruction word of each segment's one routine: LEA d16(A5),A0 (main clears its record), JSR d16(A5),
# MOVE.W #imm,D0.
PROLOGUE = {1: 0x41ED, 2: 0x4EAD, 3: 0x303C}
STR_128 = b"Darling M1 ok"
EXPECTED = {("CODE", 0), ("CODE", 1), ("CODE", 2), ("CODE", 3), ("STR ", 128), ("SIZE", -1)}

# What the app must leave in M1.result: the record layout (m1.inc's R_ offsets), filled with the values the plan
# row asks for.
RECORD_MAGIC = b"M1R1"
PATCH_COUNT = 1  # one _SysBeep call through the head patch
MEMERR_FULL = 0xFF94  # memFullErr, -108, in MemErr after the failing _NewHandle
ABSENT_BITS = 0x0003  # the unnamed OS slot shares _Unimplemented, SysBeep does not
CHAIN = 0x1236  # segment 3 returns 0x1234, segment 2 adds 2
HANDLE_MARKER = 0x4D31
FLAGS = 0x0007  # NewHandle ok, failing NewHandle consistent, STR found


class Fail(Exception):
    pass


def need(cond, msg):
    if not cond:
        raise Fail(msg)


def parse_rsrc(blob):
    """Returns {(type, id): (file offset of the data, data)} for every resource in a resource fork."""
    need(len(blob) >= 28, "resource file shorter than a header and a map")
    data_off, map_off, data_len, map_len = struct.unpack(">4I", blob[:16])
    need(data_off == 256 or data_off >= 16, "data offset %d overlaps the header" % data_off)
    need(map_off == data_off + data_len, "map offset %d is not just after the data (%d)" % (map_off, data_off + data_len))
    need(map_off + map_len <= len(blob), "map runs past the end of the file")
    rmap = blob[map_off:map_off + map_len]
    types_off, names_off = struct.unpack(">2H", rmap[24:28])
    need(types_off >= 28, "type list offset %d is inside the map header" % types_off)
    ntypes = struct.unpack(">H", rmap[types_off:types_off + 2])[0] + 1
    out = {}
    for i in range(ntypes):
        e = types_off + 2 + 8 * i
        rtype, nres_m1, refs_off = struct.unpack(">4sHH", rmap[e:e + 8])
        for j in range(nres_m1 + 1):
            r = types_off + refs_off + 12 * j
            rid, _name, attr_off = struct.unpack(">hHI", rmap[r:r + 8])
            d = data_off + (attr_off & 0xFFFFFF)
            need(d + 4 <= data_off + data_len, "%r %d: data offset outside the data area" % (rtype, rid))
            (length,) = struct.unpack(">I", blob[d:d + 4])
            need(d + 4 + length <= data_off + data_len, "%r %d: length runs past the data area" % (rtype, rid))
            key = (rtype.decode("mac_roman"), rid)
            need(key not in out, "duplicate resource %r" % (key,))
            out[key] = (d + 4, blob[d + 4:d + 4 + length])
    return out


def check(res):
    need(set(res) == EXPECTED, "resources are %r, expected exactly %r" % (sorted(res), sorted(EXPECTED)))

    code0 = res[("CODE", 0)][1]
    need(len(code0) >= 16, "CODE 0 is %d bytes, shorter than its 16-byte header" % len(code0))
    above, below, jt_len, jt_off = struct.unpack(">4I", code0[:16])
    jt = code0[16:]
    need(jt_len == len(jt), "CODE 0 says the jump table is %d bytes, it is %d" % (jt_len, len(jt)))
    need(jt_len % 8 == 0 and jt_len > 0, "jump table length %d is not a whole number of 8-byte entries" % jt_len)
    need(jt_off == 32, "jump table at %d(A5); the application parameters are 32 bytes" % jt_off)
    need(above == jt_off + jt_len, "size above A5 is %d, the parameters and the table need %d" % (above, jt_off + jt_len))
    need(below == BELOW_A5, "size of globals is %d, the fixture's globals reach down to -%d(A5)" % (below, BELOW_A5))

    entries = []
    for i in range(jt_len // 8):
        offset, move, seg, trap = struct.unpack(">HHHH", jt[8 * i:8 * i + 8])
        need(move == MOVE_W_IMM_PREDEC_SP, "entry %d: instruction word 0x%04X, expected MOVE.W #n,-(SP) (0x3F3C)" % (i, move))
        need(trap == LOAD_SEG, "entry %d: trap word 0x%04X, expected _LoadSeg (0x%04X)" % (i, trap, LOAD_SEG))
        need(seg in PROLOGUE and ("CODE", seg) in res, "entry %d names segment %d, which is not CODE 1..3" % (i, seg))
        size = len(res[("CODE", seg)][1])
        target = HEADER + offset
        need(offset % 2 == 0 and target + 2 <= size,
             "entry %d: offset %d is not an even offset inside CODE %d (%d bytes, header %d)" % (i, offset, seg, size, HEADER))
        word = struct.unpack(">H", res[("CODE", seg)][1][target:target + 2])[0]
        need(word == PROLOGUE[seg], "entry %d: CODE %d at 4 + %d starts 0x%04X, the routine starts 0x%04X" % (i, seg, offset, word, PROLOGUE[seg]))
        entries.append((offset, seg))
    need(len(entries) == JT_ENTRIES, "%d entries, expected %d" % (len(entries), JT_ENTRIES))
    need([s for _, s in entries] == [1, 2, 3], "entries serve segments %r, expected 1, 2, 3" % [s for _, s in entries])

    # Each segment's header: the offset of its first entry from the start of the table, and how many it has.
    for seg in (1, 2, 3):
        code = res[("CODE", seg)][1]
        need(len(code) > 4, "CODE %d has no code after its header" % seg)
        first, count = struct.unpack(">HH", code[:4])
        mine = [i for i, (_, s) in enumerate(entries) if s == seg]
        need(mine, "no jump table entry serves CODE %d" % seg)
        need(mine == list(range(mine[0], mine[0] + len(mine))), "CODE %d entries are not contiguous in the table" % seg)
        need((first, count) == (8 * mine[0], len(mine)),
             "CODE %d header says first entry %d, count %d; the table has %d, %d" % (seg, first, count, 8 * mine[0], len(mine)))

    def entry_for_call(disp, caller):
        """A JSR d16(A5) lands on entry + 2, two bytes into an entry of the table at jt_off(A5)."""
        rel = disp - jt_off - 2
        need(rel >= 0 and rel % 8 == 0 and rel // 8 < len(entries),
             "CODE %d calls %d(A5), which is not a jump table entry address (entry + 2)" % (caller, disp))
        return entries[rel // 8][1]

    # Segment 1 reaches segment 2 through the table; segment 2 reaches segment 3 at the start of its routine.
    code1 = res[("CODE", 1)][1]
    calls1 = [struct.unpack(">h", code1[i + 2:i + 4])[0] for i in range(HEADER, len(code1) - 3, 2)
              if struct.unpack(">H", code1[i:i + 2])[0] == JSR_D16_A5]
    need(any(entry_for_call(d, 1) == 2 for d in calls1), "CODE 1 has no JSR through the jump table into segment 2")
    code2 = res[("CODE", 2)][1]
    need(struct.unpack(">H", code2[HEADER:HEADER + 2])[0] == JSR_D16_A5, "CODE 2's routine does not start with JSR d16(A5)")
    need(entry_for_call(struct.unpack(">h", code2[HEADER + 2:HEADER + 4])[0], 2) == 3, "CODE 2's first call does not reach a segment 3 entry")

    size = res[("SIZE", -1)][1]
    need(len(size) == 10, "SIZE -1 is %d bytes, expected flags word and two longs" % len(size))
    flags, preferred, minimum = struct.unpack(">HII", size)
    need(flags == SIZE_FLAGS, "SIZE -1 flags are 0x%04X, expected is32BitCompatible only (0x%04X)" % (flags, SIZE_FLAGS))
    need(0 < minimum <= preferred, "SIZE -1 minimum %d and preferred %d are not 0 < min <= preferred" % (minimum, preferred))

    pstr = res[("STR ", 128)][1]
    need(pstr == bytes([len(STR_128)]) + STR_128, "STR 128 is %r, expected the Pascal string %r" % (pstr, STR_128))
    need(len(STR_128) <= 15, "the result record holds 15 characters of the string")
    return entries


def expected_result():
    rec = bytearray(RECORD_MAGIC)
    rec += (bytes([len(STR_128)]) + STR_128).ljust(16, b"\0")
    rec += struct.pack(">6H", PATCH_COUNT, MEMERR_FULL, ABSENT_BITS, CHAIN, HANDLE_MARKER, FLAGS)
    need(len(rec) == 32, "record is %d bytes, expected 32" % len(rec))
    return bytes(rec)


def main(argv):
    want_result = argv[1:2] == ["--expected-result"]
    args = argv[2:] if want_result else argv[1:]
    if len(args) != 1:
        sys.exit(__doc__.split("\n\n")[0])
    try:
        res = parse_rsrc(open(args[0], "rb").read())
        check(res)
        if want_result:
            print(expected_result().hex())
        else:
            print("structure ok: %s" % ", ".join("%s %d" % k for k in sorted(res)))
    except Fail as e:
        sys.exit("check_structure: FAIL: %s" % e)


if __name__ == "__main__":
    main(sys.argv)

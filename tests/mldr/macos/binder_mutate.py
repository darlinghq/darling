#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Craft malformed binder inputs from the valid test executable or dylib (arm64).
Usage: binder_mutate.py KIND SRC DST   (run with python3 -I). Kinds that edit binds take the guest
executable, rebase_* and sym_* kinds take the dylib; binder_run.sh lists which is which."""
import struct
import sys

LC_SEGMENT_64, LC_SYMTAB, LC_DYSYMTAB, LC_LOAD_DYLIB = 0x19, 0x2, 0xB, 0xC
LC_DYLD_INFO_ONLY, LC_DYLD_CHAINED_FIXUPS = 0x80000022, 0x80000034
LC_MAIN, LC_ID_DYLIB, LC_UNIXTHREAD, UNKNOWN_LC = 0x80000028, 0xD, 0x5, 0x80000040
SYM = b"_sys_exit\0"
M64 = (1 << 64) - 1


def uleb(n):
    out = bytearray()
    while True:
        b, n = n & 0x7F, n >> 7
        out.append(b | (0x80 if n else 0))
        if not n:
            return bytes(out)


def sleb(n):
    out = bytearray()
    while True:
        b, n = n & 0x7F, n >> 7  # python shifts are arithmetic
        done = (n == 0 and not b & 0x40) or (n == -1 and b & 0x40)
        out.append(b | (0 if done else 0x80))
        if done:
            return bytes(out)


def segs(d):
    """[(name, vmaddr, vmsize, fileoff, filesize, cmd offset)] in load-command order."""
    out, off = [], 32
    for _ in range(struct.unpack_from("<I", d, 16)[0]):
        c, size = struct.unpack_from("<II", d, off)
        if c == LC_SEGMENT_64:
            out.append((d[off + 8:off + 24].rstrip(b"\0").decode(),) + struct.unpack_from("<QQQQ", d, off + 24) + (off,))
        off += size
    return out


def symbols(d):
    """[(name, n_type, value, file offset of the nlist)] of the whole symbol table."""
    sym = find(d, LC_SYMTAB)
    symoff, nsyms, stroff = struct.unpack_from("<III", d, sym + 8)
    out = []
    for i in range(nsyms):
        o = symoff + 16 * i
        strx, t = struct.unpack_from("<IB", d, o)
        name = d[stroff + strx:d.index(b"\0", stroff + strx)].decode()
        out.append((name, t, struct.unpack_from("<Q", d, o + 8)[0], o))
    return out


def add_cmds(d, blob, n):
    """Append n load commands in the header padding (images are linked with -headerpad)."""
    ncmds, size = struct.unpack_from("<II", d, 16)
    assert not any(d[32 + size:32 + size + len(blob)]), "no header padding"
    d[32 + size:32 + size + len(blob)] = blob
    struct.pack_into("<II", d, 16, ncmds + n, size + len(blob))


def dylib_cmd(name, cmd=LC_LOAD_DYLIB):
    size = (24 + len(name) + 1 + 7) & ~7
    return struct.pack("<IIIIII", cmd, size, 24, 0, 0, 0) + name.ljust(size - 24, b"\0")


def find(d, cmd):
    off = 32
    for _ in range(struct.unpack_from("<I", d, 16)[0]):
        c, size = struct.unpack_from("<II", d, off)
        if c == cmd:
            return off
        off += size
    raise SystemExit("load command %#x not found" % cmd)


def bind_ops(ordinal=0x12, seg=2, off=0, done=True, sym=SYM):
    return bytes([ordinal, 0x40]) + sym + bytes([0x51, 0x70 | seg]) + uleb(off) + b"\x90" + (b"\0" if done else b"")


def put_long(d, stream, which):
    """Replace the bind (which=16) or rebase (which=8) stream by one appended to the file inside __LINKEDIT."""
    link = [s for s in segs(d) if s[0] == "__LINKEDIT"][0]
    assert link[3] + link[4] == len(d), "__LINKEDIT is not last"
    info = find(d, LC_DYLD_INFO_ONLY)
    struct.pack_into("<II", d, info + which, len(d), len(stream))
    struct.pack_into("<Q", d, link[5] + 48, link[4] + len(stream))
    d += stream


def decode_binds(d):
    """(symbol, segment, offset) of each bind in the linker's own stream (only the opcodes it emits)."""
    info = find(d, LC_DYLD_INFO_ONLY)
    start, size = struct.unpack_from("<II", d, info + 16)
    s, i, out, sym, seg, off = d[start:start + size], 0, [], None, 0, 0
    while True:
        op, imm = s[i] & 0xF0, s[i] & 0xF
        i += 1
        if op == 0x40:
            end = s.index(b"\0", i)
            sym, i = bytes(s[i:end + 1]), end + 1
        elif op == 0x70:
            seg, off = imm, 0
            shift = 0
            while True:
                b = s[i]; i += 1
                off |= (b & 0x7F) << shift; shift += 7
                if not b & 0x80:
                    break
        elif op == 0x90:
            out.append((sym, seg, off)); off += 8
        elif op == 0x00:
            return out
        else:
            assert op in (0x10, 0x50), "unexpected opcode in the linker's bind stream"


def main():
    kind, src, dst = sys.argv[1:4]
    d = bytearray(open(src, "rb").read())
    info = find(d, LC_DYLD_INFO_ONLY)
    bind = lambda s: put_long(d, s, 16)
    rebase = lambda s: put_long(d, s, 8)
    # executable: segments are 0 __PAGEZERO, 1 __TEXT, 2 __DATA_CONST, 3 __LINKEDIT
    if kind == "bad_opcode":
        bind(bytes([0xE0]) + bind_ops())
    elif kind == "ordinal_range":
        bind(bind_ops(ordinal=0x19))
    elif kind == "ordinal_unloaded":  # ordinal 1 is the libSystem stand-in, which is never loaded
        bind(bind_ops(ordinal=0x11))
    elif kind == "special_ordinal":
        bind(bytes([0x3F]) + bind_ops())
    elif kind == "symbol_missing":
        bind(bind_ops(sym=b"_sys_nothing\0"))
    elif kind == "seg_index":
        bind(bind_ops(seg=9))
    elif kind == "bind_pagezero":
        bind(bind_ops(seg=0))
    elif kind == "bind_offset":
        bind(bind_ops(off=0xFFFF))
    elif kind == "bind_ro":  # __TEXT is mapped but not writable
        bind(bind_ops(seg=1))
    elif kind == "trunc_symbol":
        bind(bytes([0x12, 0x40]) + b"_sys")
    elif kind == "no_done":
        bind(bind_ops(done=False))
    elif kind == "trunc_uleb":
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72]))
    elif kind == "trunc_sleb":
        bind(bytes([0x12, 0x60, 0x80]))
    elif kind == "uleb_overflow":
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72]) + b"\xff" * 9 + b"\x7f")
    elif kind == "no_symbol":
        bind(bytes([0x12, 0x51, 0x72, 0x00, 0x90, 0x00]))
    elif kind == "bad_type":
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x52, 0x72, 0x00, 0x90, 0x00]))
    elif kind == "threaded":
        bind(bytes([0xD0, 0x00]))
    elif kind == "bind_oob":  # stream claims to extend past __LINKEDIT
        struct.pack_into("<I", d, info + 20, 0x100000)
    elif kind == "lazy":
        struct.pack_into("<I", d, info + 36, 8)
    elif kind == "weak":
        struct.pack_into("<I", d, info + 28, 8)
    elif kind == "chained":
        struct.pack_into("<I", d, info, LC_DYLD_CHAINED_FIXUPS)
    elif kind == "dylib_nameoff":
        struct.pack_into("<I", d, find(d, LC_LOAD_DYLIB) + 8, 4)
    elif kind == "dylib_unterminated":
        o = find(d, LC_LOAD_DYLIB)
        size = struct.unpack_from("<I", d, o + 4)[0]
        d[o + 24:o + size] = b"A" * (size - 24)
    # dylib: segments are 0 __TEXT, 1 __DATA, 2 __LINKEDIT
    elif kind == "rebase_outside":
        rebase(bytes([0x11, 0x21]) + uleb(0xFFFF) + bytes([0x51, 0x00]))
    elif kind == "rebase_unaligned":
        rebase(bytes([0x11, 0x21, 0x04, 0x51, 0x00]))
    elif kind == "rebase_end":  # exactly at the end of __DATA
        rebase(bytes([0x11, 0x21]) + uleb(segs(d)[1][2]) + bytes([0x51, 0x00]))
    elif kind == "rebase_huge_n":
        rebase(bytes([0x11, 0x21, 0x00, 0x60]) + uleb(1 << 40) + b"\x00")
    elif kind == "rebase_run_wrap":
        rebase(bytes([0x11, 0x21, 0x00, 0x60]) + uleb(1 << 62) + b"\x00")
    elif kind == "rebase_stride_wrap":
        rebase(bytes([0x11, 0x21, 0x00, 0x80]) + uleb(2) + uleb(M64 - 7) + b"\x00")
    elif kind == "rebase_segidx":  # segment index past the table
        rebase(bytes([0x11, 0x29, 0x00, 0x51, 0x00]))
    elif kind == "rebase_ro":
        rebase(bytes([0x11, 0x20, 0x00, 0x51, 0x00]))
    elif kind == "rebase_badop":
        rebase(bytes([0xF0, 0x00]))
    elif kind == "rebase_trunc":
        rebase(bytes([0x11, 0x21]))
    elif kind == "rebase_no_done":
        rebase(bytes([0x11, 0x21, 0x00, 0x51]))
    elif kind == "rebase_type":
        rebase(bytes([0x12, 0x21, 0x00, 0x51, 0x00]))
    elif kind == "sym_extdef":  # extdef range runs past the symbol table
        struct.pack_into("<I", d, find(d, LC_DYSYMTAB) + 20, 1000)
    elif kind == "sym_exact":  # symbol count cut to end exactly at the last external symbol: still valid
        sym, dsym = find(d, LC_SYMTAB), find(d, LC_DYSYMTAB)
        iext, next_ = struct.unpack_from("<II", d, dsym + 16)
        struct.pack_into("<I", d, sym + 12, iext + next_)
    elif kind == "sym_stroff":  # string table outside the file
        struct.pack_into("<I", d, find(d, LC_SYMTAB) + 16, len(d) + 0x10000)
    elif kind == "sym_strx":  # first external symbol's name offset past the string table
        sym, dsym = find(d, LC_SYMTAB), find(d, LC_DYSYMTAB)
        symoff = struct.unpack_from("<I", d, sym + 8)[0]
        iext = struct.unpack_from("<I", d, dsym + 16)[0]
        struct.pack_into("<I", d, symoff + iext * 16, 0xFFFFFF)
    elif kind == "ordinal_edge":  # ordinal ndeps+1
        bind(bind_ops(ordinal=0x13))
    elif kind == "bind_unaligned":
        bind(bind_ops(off=4))
    elif kind in ("bind_end", "bind_past"):  # exactly at the end of the segment, and one slot past it
        bind(bind_ops(off=segs(d)[2][2] + (0 if kind == "bind_end" else 8)))
    elif kind == "bind_huge_n":  # count far beyond the segment, stride 8
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72, 0x00, 0xC0]) + uleb(1 << 40) + uleb(0) + b"\x00")
    elif kind == "bind_run_wrap":  # n * stride would wrap
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72, 0x00, 0xC0]) + uleb(1 << 62) + uleb(0) + b"\x00")
    elif kind == "bind_stride_wrap":  # skip makes the stride wrap to 0
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72, 0x00, 0xC0]) + uleb(2) + uleb(M64 - 7) + b"\x00")
    elif kind == "bind_post_wrap":
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72, 0x00, 0xA0]) + uleb(M64 - 7) + b"\x00")
    elif kind == "bind_vmsize4":  # segment size not a multiple of 8: the last 4 bytes are no slot
        o = segs(d)[2][5]
        struct.pack_into("<QQQ", d, o + 32, 0x3FFC, segs(d)[2][3], 0x3FFC)  # vmsize, fileoff, filesize
        bind(bind_ops(off=0x3FF8))
    elif kind == "uleb_bit1":  # payload bit 1 in the tenth uleb128 byte does not fit in 64 bits
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72]) + b"\xff" * 9 + b"\x02\x90\x00")
    elif kind == "uleb_long":  # an 11-byte uleb128
        bind(bytes([0x12, 0x40]) + SYM + bytes([0x51, 0x72]) + b"\x80" * 10 + b"\x01\x90\x00")
    elif kind == "sleb_overflow":
        bind(bytes([0x12, 0x60]) + b"\x80" * 10 + b"\x01\x00")
    elif kind == "empty_dep":  # dependency 1 gets an empty name, bound through ordinal 1
        o = find(d, LC_LOAD_DYLIB)
        d[o + 24:o + struct.unpack_from("<I", d, o + 4)[0]] = b"\0" * (struct.unpack_from("<I", d, o + 4)[0] - 24)
        bind(bind_ops(ordinal=0x11))
    elif kind == "no_id":  # dylib without LC_ID_DYLIB
        struct.pack_into("<I", d, find(d, LC_ID_DYLIB), UNKNOWN_LC)
    elif kind == "max_segs":  # 14 more zerofill segments: 18 in total
        end = max(s[1] + s[2] for s in segs(d)) + 0x10000
        add_cmds(d, b"".join(struct.pack("<II16sQQQQIIII", LC_SEGMENT_64, 72, b"__X%d" % i, end + 0x4000 * i, 0x4000, 0, 0, 3, 3, 0, 0)
                             for i in range(14)), 14)
    elif kind in ("deps_edge", "max_deps"):  # as many dependencies as MACHO_MAX_DEPS allows, and one more
        have, off = 0, 32
        for _ in range(struct.unpack_from("<I", d, 16)[0]):
            cmd, size = struct.unpack_from("<II", d, off)
            have, off = have + (cmd == LC_LOAD_DYLIB), off + size
        more = 256 + (kind == "max_deps") - have
        add_cmds(d, b"".join(dylib_cmd(b"@x%d" % i) for i in range(more)), more)
    elif kind in ("cmds_edge", "max_cmds"):  # load commands that just fill the header buffer (HDR_BUF), and 8 bytes more
        room = 65536 + 8 * (kind == "max_cmds") - 32 - struct.unpack_from("<I", d, 20)[0]
        add_cmds(d, struct.pack("<II", UNKNOWN_LC, room) + b"\0" * (room - 8), 1)
    elif kind in ("name_edge", "dylib_name_long"):  # the longest name that fits MACHO_NAME_MAX, and one byte more
        add_cmds(d, dylib_cmd(b"A" * (1023 + (kind == "dylib_name_long"))), 1)
    elif kind == "zerofill_first":  # __PAGEZERO becomes a zerofill segment at file offset 0, before __TEXT
        z = segs(d)[0][5]
        struct.pack_into("<Q", d, z + 32, 0x4000)  # vmsize
        struct.pack_into("<II", d, z + 56, 3, 3)    # maxprot, initprot
    elif kind == "unixthread":  # LC_MAIN replaced by an LC_UNIXTHREAD whose pc is the unslid entry
        m = find(d, LC_MAIN)
        pc = segs(d)[1][1] + struct.unpack_from("<Q", d, m + 8)[0]
        struct.pack_into("<I", d, m, UNKNOWN_LC)
        add_cmds(d, struct.pack("<IIII", LC_UNIXTHREAD, 288, 6, 68) + struct.pack("<32Q", *([0] * 32)) + struct.pack("<Q", pc) + b"\0" * 8, 1)
    elif kind == "info_short":
        struct.pack_into("<I", d, info + 4, 40)
    elif kind == "symtab_short":
        struct.pack_into("<I", d, find(d, LC_SYMTAB) + 4, 16)
    elif kind == "dysymtab_short":
        struct.pack_into("<I", d, find(d, LC_DYSYMTAB) + 4, 64)
    elif kind == "main_short":
        struct.pack_into("<I", d, find(d, LC_MAIN) + 4, 16)
    elif kind == "synth_bind":  # exe: the linker's binds plus every bind opcode, writing synth_tbl
        t = [s for s in symbols(d) if s[0] == "_synth_tbl"][0][2]
        seg = [i for i, s in enumerate(segs(d)) if s[1] <= t < s[1] + s[2]][0]
        off = t - segs(d)[seg][1]
        s = b""
        for sym, g, o in decode_binds(d):
            s += bytes([0x12, 0x40]) + sym + bytes([0x51, 0x70 | g]) + uleb(o) + b"\x90"
        s += bytes([0x20, 0x02, 0x40]) + b"_sys_write\0" + bytes([0x51, 0x70 | seg, 0x00, 0xC0, 0x00, 0x00, 0x70 | seg]) + uleb(off) + b"\x90"  # empty run, then [0] via a uleb ordinal
        s += b"\x12\xa0" + uleb(8)                  # [1], then skip [2]
        s += b"\xb1"                                 # [3], scaled imm skips [4]
        s += b"\x80" + uleb(8)                       # skip [5]
        s += b"\xc0" + uleb(3) + uleb(8)             # [6] [8] [10]
        s += b"\x60" + sleb(5) + b"\x90"            # [12] = +5
        s += b"\x60" + sleb(-3) + b"\x90"           # [13] = -3 (one-byte sleb sign extension)
        s += b"\x60" + sleb(-200) + b"\x90"         # [14] = -200 (two-byte sleb)
        s += b"\x60\x00\x30\x40" + b"_synth_tbl\0" + b"\x90\x00"  # [15] = self ordinal
        put_long(d, s, 16)
    elif kind == "synth_rebase":  # dylib: rebase opcodes that must pick exactly the slots the guest expects
        t = [s for s in symbols(d) if s[0] == "_sys_tbl"][0][2] - segs(d)[1][1]
        s = bytes([0x11, 0x21, 0x00, 0x50, 0x21]) + uleb(t) + bytes([0x52, 0x41, 0x60]) + uleb(2) + b"\x30" + uleb(8) + b"\x70" + uleb(8)
        s += b"\x80" + uleb(3) + uleb(8) + b"\x30" + uleb(M64 - 7) + b"\x51"
        s += b"\x21" + uleb(segs(d)[1][2] - 8) + b"\x51\x00"  # the last slot of the segment
        put_long(d, s, 8)
    elif kind in ("sym_t0e", "sym_t03", "sym_t01"):  # _sys_exit stops being an external defined symbol
        o = [s for s in symbols(d) if s[0] == "_sys_exit"][0][3]
        d[o + 4] = int(kind[5:], 16)
    elif kind == "sym_unterminated":  # string table ends before the last name's NUL
        sym = find(d, LC_SYMTAB)
        stroff = struct.unpack_from("<I", d, sym + 16)[0]
        end = max(d.index(b"\0", stroff + struct.unpack_from("<I", d, s[3])[0]) for s in symbols(d) if s[1] == 0x0F)
        struct.pack_into("<I", d, sym + 20, end - stroff)
    else:
        raise SystemExit("unknown kind " + kind)
    open(dst, "wb").write(d)


main()

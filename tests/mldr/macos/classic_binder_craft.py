#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutate a 32-bit classic Mach-O (ppc BE or i386 LE) to test every failure path of the classic binder.
Usage: classic_binder_craft.py MODE IN_BIN OUT_BIN"""
import struct
import sys

def parse(b):
    magic = struct.unpack("<I", b[:4])[0]
    if magic == 0xfeedface:
        e = "<"
    elif magic == 0xcefaedfe:
        e = ">"
    else:
        raise SystemExit("not a 32-bit Mach-O")
    _, cputype, cpusub, ft, ncmds, scmds, flags = struct.unpack(e + "7I", b[:28])
    p = 28
    sym = None
    dysym = None
    ptr_sects = []
    segs = []
    for _ in range(ncmds):
        cmd, sz = struct.unpack(e + "2I", b[p:p + 8])
        if cmd == 1:  # LC_SEGMENT
            name = b[p + 8:p + 24].split(b"\0")[0].decode("latin1")
            vm, vms, fo, fs, mp, ip, ns, sf = struct.unpack(e + "8I", b[p + 24:p + 56])
            segs.append((p, name, vm, vms, mp, ip))
            for j in range(ns):
                sp = p + 56 + j * 68
                sn = b[sp:sp + 16].split(b"\0")[0].decode("latin1")
                sa, ss = struct.unpack(e + "2I", b[sp + 32:sp + 40])
                sflg, r1, r2 = struct.unpack(e + "3I", b[sp + 56:sp + 68])
                if (sflg & 0xff) in (6, 7, 8):
                    ptr_sects.append((sp, name, sn, sflg & 0xff, sa, ss, r1, r2))
        elif cmd == 2:
            sym = (p, *struct.unpack(e + "4I", b[p + 8:p + 24]))
        elif cmd == 0xb:
            dysym = (p, *struct.unpack(e + "6I", b[p + 56:p + 80]))
        p += sz
    return e, cputype, flags, segs, ptr_sects, sym, dysym

def set_u32(buf, e, off, val):
    buf[off:off + 4] = struct.pack(e + "I", val & 0xffffffff)

def pack_reloc_w1(e, sym, pcrel, length, ext, rtype):
    if e == ">":
        return ((sym & 0xffffff) << 8) | ((pcrel & 1) << 7) | ((length & 3) << 5) | ((ext & 1) << 4) | (rtype & 0xf)
    return (sym & 0xffffff) | ((pcrel & 1) << 24) | ((length & 3) << 25) | ((ext & 1) << 27) | ((rtype & 0xf) << 28)

def unpack_reloc_w1(e, w1):
    if e == ">":
        return w1 >> 8, (w1 >> 7) & 1, (w1 >> 5) & 3, (w1 >> 4) & 1, w1 & 0xf
    return w1 & 0xffffff, (w1 >> 24) & 1, (w1 >> 25) & 3, (w1 >> 27) & 1, (w1 >> 28) & 0xf

def mut_extrel(buf, e, dysym, fn):
    assert dysym and dysym[4] > 0, "binary needs nextrel > 0"
    off = dysym[3]
    w0, w1 = struct.unpack(e + "2I", buf[off:off + 8])
    sym, pcrel, length, ext, rtype = unpack_reloc_w1(e, w1)
    w0, w1 = fn(w0, sym, pcrel, length, ext, rtype)
    set_u32(buf, e, off, w0)
    set_u32(buf, e, off + 4, w1)

def mut_locrel(buf, e, dysym, fn):
    assert dysym and dysym[6] > 0, "binary needs nlocrel > 0"
    off = dysym[5]
    w0, w1 = struct.unpack(e + "2I", buf[off:off + 8])
    sym, pcrel, length, ext, rtype = unpack_reloc_w1(e, w1)
    w0, w1 = fn(w0, sym, pcrel, length, ext, rtype)
    set_u32(buf, e, off, w0)
    set_u32(buf, e, off + 4, w1)

def main():
    if len(sys.argv) != 4:
        raise SystemExit("usage: classic_binder_craft.py MODE IN OUT")
    mode, src, dst = sys.argv[1], sys.argv[2], sys.argv[3]
    buf = bytearray(open(src, "rb").read())
    e, cputype, flags, segs, ptr_sects, sym, dysym = parse(buf)
    text_seg = next((s for s in segs if s[1] == "__TEXT"), None)

    if mode == "scattered_loc":
        mut_locrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0 | 0x80000000, pack_reloc_w1(e, s, p, l, ex, rt)))
    elif mode == "scattered_ext":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0 | 0x80000000, pack_reloc_w1(e, s, p, l, ex, rt)))
    elif mode == "bad_loc":
        mut_locrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, p, l, ex, 1)))
    elif mode == "loc_pcrel":
        mut_locrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, 1, l, ex, rt)))
    elif mode == "loc_ext":
        mut_locrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, p, l, 1, rt)))
    elif mode == "loc_len":
        mut_locrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, p, 1, ex, rt)))
    elif mode == "bad_ext":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, p, l, ex, 1)))
    elif mode == "ext_nonext":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, s, p, l, 0, rt)))
    elif mode == "ext_oob":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (0x90000, pack_reloc_w1(e, s, p, l, ex, rt)))
    elif mode == "ext_straddle":
        end_va = text_seg[2] + text_seg[3] - 2
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (end_va, pack_reloc_w1(e, s, p, l, ex, rt)))
    elif mode == "ext_ro":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (text_seg[2] + 0x100, pack_reloc_w1(e, s, p, l, ex, rt)))
    elif mode == "flat":
        set_u32(buf, e, 24, flags & ~0x80)
    elif mode == "prebound":
        set_u32(buf, e, 24, flags | 0x10)  # MH_PREBOUND
    elif mode == "split_segs":
        set_u32(buf, e, 24, flags | 0x20)
    elif mode == "sym_idx":
        mut_extrel(buf, e, dysym, lambda w0, s, p, l, ex, rt: (w0, pack_reloc_w1(e, sym[2] + 5, p, l, ex, rt)))
    elif mode in ("sym_stab", "sym_abs", "sym_undef_local", "special_ord", "bad_ord"):
        off = dysym[3]
        _, w1 = struct.unpack(e + "2I", buf[off:off + 8])
        symidx = unpack_reloc_w1(e, w1)[0]
        nl = sym[1] + symidx * 12
        if mode == "sym_stab":
            buf[nl + 4] = 0x2e  # N_BNSYM (STAB + N_SECT)
        elif mode == "sym_abs":
            buf[nl + 4] = 0x03  # N_ABS | N_EXT
        elif mode == "sym_undef_local":
            buf[nl + 4] = 0x00  # N_UNDF without N_EXT
        elif mode == "special_ord":
            desc = struct.unpack(e + "H", buf[nl + 6:nl + 8])[0]
            buf[nl + 6:nl + 8] = struct.pack(e + "H", (desc & 0x00ff) | 0xfe00)
        else:
            desc = struct.unpack(e + "H", buf[nl + 6:nl + 8])[0]
            buf[nl + 6:nl + 8] = struct.pack(e + "H", (desc & 0x00ff) | 0x0200)
    elif mode == "missing_sym":
        p = buf.find(b"_write\0")
        assert p != -1
        buf[p + 1:p + 6] = b"xrite"
    elif mode == "hi32_sym":
        p = buf.find(b"_write\0")
        assert p != -1
        strx = p - sym[3]
        for idx in range(sym[2]):
            nl = sym[1] + idx * 12
            if struct.unpack(e + "I", buf[nl:nl + 4])[0] == strx and (buf[nl + 4] & 0x0f) == 0x0f:
                set_u32(buf, e, nl + 8, 0x90000000)
                break
        else:
            raise SystemExit("write sym not found")
    elif mode == "ind_trunc":
        set_u32(buf, e, dysym[0] + 60, 0x7fffffff)
    elif mode == "ind_oob":
        ps = next(s for s in ptr_sects if s[3] in (6, 7))
        set_u32(buf, e, ps[0] + 60, dysym[2])
    elif mode == "ind_unaligned":
        ps = next(s for s in ptr_sects if s[3] in (6, 7))
        set_u32(buf, e, ps[0] + 36, 3)
    elif mode == "ind_special":
        ps = next(s for s in ptr_sects if s[3] in (6, 7))
        set_u32(buf, e, dysym[1] + ps[6] * 4, 0xc0000000)
    elif mode == "stub_bad_w":
        # Retype writable __DATA.__nl_symbol_ptr to S_SYMBOL_STUBS (stride 6) so writable bad-stub check triggers.
        ps = next(s for s in ptr_sects if s[3] in (6, 7))
        old_flg = struct.unpack(e + "I", buf[ps[0] + 56:ps[0] + 60])[0]
        set_u32(buf, e, ps[0] + 56, (old_flg & ~0xff) | 8)
        set_u32(buf, e, ps[0] + 64, 6)
    elif mode == "stub_local_ind":
        ps = next(s for s in ptr_sects if s[3] == 8 and s[7] == 5)
        set_u32(buf, e, dysym[1] + ps[6] * 4, 0x80000000)
    elif mode == "locrel_trunc":
        set_u32(buf, e, dysym[0] + 76, 0x7fffffff)
    elif mode == "extrel_trunc":
        set_u32(buf, e, dysym[0] + 68, 0x7fffffff)
    elif mode == "ptr_oob":
        ps = next(s for s in ptr_sects if s[3] in (6, 7))
        set_u32(buf, e, ps[0] + 36, 0x2000)
    elif mode == "make_jump5":
        ps = next(s for s in ptr_sects if s[3] == 8 and s[7] == 6)
        sa, ss, va_t = ps[4], ps[5], text_seg[2]
        assert ss == 12
        set_u32(buf, e, ps[0] + 36, 10)
        set_u32(buf, e, ps[0] + 64, 5)
        stub_fo = sa - va_t
        buf[stub_fo:stub_fo + 12] = b"\xf4" * 12  # hlt traps unless patched to 0xe9 rel32
        hits = 0
        for pos in range(0, stub_fo - 4):
            if buf[pos] == 0xe8:
                rel = struct.unpack("<i", buf[pos + 1:pos + 5])[0]
                if va_t + pos + 5 + rel == sa + 6:
                    buf[pos + 1:pos + 5] = struct.pack("<i", rel - 1)
                    hits += 1
        assert hits == 1
    else:
        raise SystemExit("unknown mode: " + mode)

    open(dst, "wb").write(buf)


main()

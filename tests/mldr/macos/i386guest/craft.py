#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# craft.py MODE IN OUT: copy a thin i386 Mach-O with one binder-visible field made hostile. Every edit asserts what it replaces.
#   symbol  hello: the first bound symbol name becomes one the library does not export
#   ordinal hello: the first bind ordinal (1) becomes 2, past the one dependency
#   rebase  io_pie: the first rebased pointer is made too large to fit 32 bits after sliding
#   strx    libSystem: the first external symbol's name offset points past the string table
#   extdef  libSystem: the external symbol range runs past the symbol table
#   cutrebase=N  io_pie: rebase_size becomes N (an opcode boundary or inside an operand)
#   cutbind  hello: bind_size ends before the final DONE
#   unaligned  hello: the first bind slot moves 2 bytes off a 4-byte boundary
#   textend  io_pie: the rebase stream is replaced by one text slot 2 bytes before the end of __TEXT
#   nodone  nodone: fail unless the bind stream is a multiple of 4 bytes with no DONE (ld64's shape the binder's end rule exists for)
#   ops  ptrs: fail unless the rebase stream has 0x40-class and the bind stream 0xb0-class scaled skips
import struct, sys

mode, src, dst = sys.argv[1:4]
d = bytearray(open(src, 'rb').read())
assert struct.unpack_from('<I', d, 0)[0] == 0xfeedface, 'not a thin i386 Mach-O'
ncmds = struct.unpack_from('<I', d, 16)[0]
cmds, off = {}, 28
segs = []
for _ in range(ncmds):
    cmd, size = struct.unpack_from('<2I', d, off)
    cmds.setdefault(cmd, off)
    if cmd == 1:
        segs.append(struct.unpack_from('<16s8I', d, off + 8))
    off += size

def uleb_end(i):
    while d[i] & 0x80: i += 1
    return i + 1

def decode(start, size, kind):
    "[(position, opcode byte)] of one dyld opcode stream, operands skipped"
    ops, i, end = [], start, start + size
    after = {'rebase': {0x20: 1, 0x30: 1, 0x60: 1, 0x70: 1, 0x80: 2}, 'bind': {0x20: 1, 0x60: 1, 0x70: 1, 0x80: 1, 0xa0: 1, 0xc0: 2}}[kind]
    while i < end:
        op = d[i]; ops.append((i, op)); i += 1
        if kind == 'bind' and op & 0xf0 == 0x40:
            while d[i]: i += 1
            i += 1
        for _ in range(after.get(op & 0xf0, 0)): i = uleb_end(i)
        if op == 0: break
    return ops

if mode.split('=')[0] in ('symbol', 'ordinal', 'rebase', 'cutrebase', 'cutbind', 'unaligned', 'textend', 'ops', 'nodone'):
    info = cmds[0x80000022]
    rebase_off, rebase_size, bind_off, bind_size = struct.unpack_from('<4I', d, info + 8)
if mode == 'symbol':
    assert d[bind_off] == 0x11 and d[bind_off + 1] == 0x40, 'unexpected bind stream start'
    i = bind_off + 2
    assert d[i:i + 7] == b'___erro', d[i:i + 7]
    d[i] = ord('x')  # ___error -> x__error
elif mode == 'ordinal':
    assert d[bind_off] == 0x11, 'first bind opcode is not SET_DYLIB_ORDINAL_IMM 1'
    d[bind_off] = 0x12
elif mode == 'rebase':
    assert d[rebase_off] == 0x11 and d[rebase_off + 1] >> 4 == 2, 'unexpected rebase stream start'
    seg, o, shift, i = d[rebase_off + 1] & 15, 0, 0, rebase_off + 2
    while True:
        b = d[i]; i += 1
        o |= (b & 0x7f) << shift; shift += 7
        if not b & 0x80: break
    name, vmaddr, vmsize, fileoff, filesize = segs[seg][:5]
    assert o + 4 <= filesize, 'rebase slot has no file bytes'
    struct.pack_into('<I', d, fileoff + o, 0xf0000000)
elif mode.startswith('cutrebase='):
    n = int(mode.split('=')[1])
    assert 0 < n < rebase_size
    struct.pack_into('<I', d, info + 12, n)
elif mode == 'cutbind':
    done = [p for p, op in decode(bind_off, bind_size, 'bind') if op == 0]
    assert done and done[0] > bind_off
    assert (done[0] - bind_off) % 4, 'a cut at a multiple of 4 is the ld64 shape the binder accepts: pick another guest'
    struct.pack_into('<I', d, info + 20, done[0] - bind_off)
elif mode == 'unaligned':
    p, op = next((p, op) for p, op in decode(bind_off, bind_size, 'bind') if op & 0xf0 == 0x70)
    assert d[p + 1] < 0x7d, 'offset operand is not a small single byte'
    d[p + 1] += 2
elif mode == 'textend':
    text = next(s for s in segs if s[0].rstrip(b'\0') == b'__TEXT')
    o = text[2] - 2  # vmsize - 2: a 4-byte slot there crosses the segment end
    assert o < 0x4000
    new = bytes([0x12, 0x21, 0x80 | o & 0x7f, o >> 7, 0x51, 0x00])
    assert len(new) <= rebase_size
    d[rebase_off:rebase_off + rebase_size] = new + bytes(rebase_size - len(new))
elif mode == 'nodone':
    assert bind_size % 4 == 0 and not any(op == 0 for _, op in decode(bind_off, bind_size, 'bind')), 'the bind stream has a DONE or is not 4k bytes'
elif mode == 'ops':
    r = {op & 0xf0 for _, op in decode(rebase_off, rebase_size, 'rebase')}
    b = {op & 0xf0 for _, op in decode(bind_off, bind_size, 'bind')}
    assert 0x40 in r, 'no ADD_ADDR_IMM_SCALED in the rebase stream'
    assert 0xb0 in b, 'no DO_BIND_ADD_ADDR_IMM_SCALED in the bind stream'
else:
    sym, dysym = cmds[2], cmds[0xb]
    symoff, nsyms, stroff, strsize = struct.unpack_from('<4I', d, sym + 8)
    iext, next_ = struct.unpack_from('<2I', d, dysym + 16)
    assert next_ > 0
    if mode == 'strx':
        struct.pack_into('<I', d, symoff + iext * 12, strsize + 16)
    elif mode == 'extdef':
        struct.pack_into('<I', d, dysym + 20, nsyms + 1)
    else:
        sys.exit('unknown mode ' + mode)
open(dst, 'wb').write(d)

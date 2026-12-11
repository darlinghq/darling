#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Emit a minimal 32-bit big-endian PowerPC Mach-O (cputype 18) test guest, no Apple tools.

Usage: mkguest.py OUT [--mode MODE] (run with python3 -I)
Modes: hello (write "hello ppc\\n" then exit(0)), badsys (an unknown syscall number),
       illegal (an all-zero word, an illegal instruction), fault (a load from unmapped memory),
       badfd (write to fd 3, exits with the errno), exit3 (exit(3)).

The guest uses the Darwin PPC convention: syscall number in r0, arguments in r3.., `sc`; the kernel
returns to the instruction after `sc` on error and skips it on success. The code is assembled by hand
from the public PowerPC instruction encodings (addi, addis, ori, sc).
"""
import struct
import sys

BASE = 0x4000          # vmaddr: 16K aligned because the arm64 macOS host has 16K pages
CODE_OFF = 0x200
SYS_EXIT, SYS_WRITE, SYS_BAD = 1, 4, 0x7FFF


def li(rt, imm):
    return 0x38000000 | (rt << 21) | (imm & 0xFFFF)          # addi rt,0,imm


def lis(rt, imm):
    return 0x3C000000 | (rt << 21) | (imm & 0xFFFF)          # addis rt,0,imm


def ori(ra, rs, imm):
    return 0x60000000 | (rs << 21) | (ra << 16) | (imm & 0xFFFF)


SC = 0x44000002
B_PLUS_4 = 0x48000004      # the kernel skips this on success; on error it runs (and falls through)


def build(mode):
    msg = b"hello ppc\n"
    if mode == "hello":
        words = []
        code_len = 4 * 11
        str_addr = BASE + CODE_OFF + code_len
        words += [li(3, 1), lis(4, str_addr >> 16), ori(4, 4, str_addr & 0xFFFF), li(5, len(msg)),
                  li(0, SYS_WRITE), SC, B_PLUS_4, li(3, 0), li(0, SYS_EXIT), SC, B_PLUS_4]
        assert len(words) * 4 == code_len
        text = b"".join(struct.pack(">I", w) for w in words) + msg
    elif mode == "badsys":
        words = [li(0, SYS_BAD), SC, B_PLUS_4, li(3, 0), li(0, SYS_EXIT), SC, B_PLUS_4]
        text = b"".join(struct.pack(">I", w) for w in words)
    elif mode == "illegal":
        text = struct.pack(">I", 0) + struct.pack(">I", 0)
    elif mode == "fault":      # lwz r3,0(r4) with r4 = 0x100000, which no segment maps
        words = [lis(4, 0x10), 0x80640000, li(0, SYS_EXIT), SC, B_PLUS_4]
        text = b"".join(struct.pack(">I", w) for w in words)
    elif mode == "badfd":      # write(3, 0, 0) must fail with EBADF (9); exit(r3) shows the errno
        words = [li(3, 3), li(4, 0), li(5, 0), li(0, SYS_WRITE), SC, B_PLUS_4, li(0, SYS_EXIT), SC, B_PLUS_4]
        text = b"".join(struct.pack(">I", w) for w in words)
    elif mode == "machself":   # r31 = mach_task_self(); exit(mach_task_self() - r31): 0 when the trap is stable
        words = [li(0, -28 & 0xFFFF), SC, 0x7C7F1B78, li(0, -28 & 0xFFFF), SC, 0x7C7F1850, li(0, SYS_EXIT), SC, B_PLUS_4]
        text = b"".join(struct.pack(">I", w) for w in words)
    elif mode == "exit3":
        words = [li(3, 3), li(0, SYS_EXIT), SC, B_PLUS_4]
        text = b"".join(struct.pack(">I", w) for w in words)
    else:
        sys.exit("mkguest: unknown mode " + mode)
    return text


def macho(text):
    nsects = 1
    seg_size = 56 + 68 * nsects
    thr_size = 16 + 40 * 4
    ncmds, sizeofcmds = 2, seg_size + thr_size
    file_len = CODE_OFF + len(text)
    vmsize = (file_len + 0x3FFF) & ~0x3FFF
    out = struct.pack(">7I", 0xFEEDFACE, 18, 0, 2, ncmds, sizeofcmds, 1)  # PPC, ALL, EXECUTE, NOUNDEFS
    out += struct.pack(">II16s8I", 1, seg_size, b"__TEXT", BASE, vmsize, 0, file_len, 5, 5, nsects, 0)
    out += struct.pack(">16s16s9I", b"__text", b"__TEXT", BASE + CODE_OFF, len(text), CODE_OFF, 2,
                       0, 0, 0x80000400, 0, 0)
    state = [0] * 40
    state[0] = BASE + CODE_OFF           # srr0 (the entry pc); r1 and the rest are set by the loader
    out += struct.pack(">4I", 5, thr_size, 1, 40) + struct.pack(">40I", *state)
    assert len(out) <= CODE_OFF
    return out + b"\0" * (CODE_OFF - len(out)) + text


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    mode = "hello"
    if "--mode" in argv:
        mode = argv[argv.index("--mode") + 1]
    with open(argv[1], "wb") as f:
        f.write(macho(build(mode)))


if __name__ == "__main__":
    main(sys.argv)

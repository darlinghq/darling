#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Hand-encoded 68000 guests (raw big-endian, loaded at 0x1000) for the harness; run.sh checks that
# Moira's disassembler reads each .bin back as its .lst text. Harness ABI: see m68k_host.cpp.
import os
import struct
import sys

LOAD = 0x1000


class Prog:
    def __init__(self):
        self.items = []  # (bytes, text or None)

    def ins(self, text, *words):
        out = b""
        for w in words:
            out += struct.pack(">I", w[1]) if isinstance(w, tuple) else struct.pack(">H", w)
        self.items.append((out, text))
        return self

    def data(self, raw):
        self.items.append((raw, None))
        return self

    def image(self):
        return b"".join(b for b, _ in self.items)

    def listing(self):
        addr, lines = LOAD, []
        for raw, text in self.items:
            if text is not None:
                lines.append("%06x: %s" % (addr, text))
            addr += len(raw)
        return "\n".join(lines) + "\n"


def L(v):
    return ("l", v & 0xFFFFFFFF)


def say(msg_ptr, text):
    """write(msg_ptr, len(text)) then exit(0); the message follows the 18 bytes of code."""
    p = Prog()
    p.ins("moveq #$1,d0", 0x7001)
    p.ins("movea.l #$%x,a0" % msg_ptr, 0x207C, L(msg_ptr))
    p.ins("moveq #$%x,d1" % len(text), 0x7200 | len(text))
    p.ins("trap #$0", 0x4E40)
    p.ins("moveq #$2,d0", 0x7002)
    p.ins("suba.l a0,a0", 0x91C8)
    p.ins("trap #$0", 0x4E40)
    assert LOAD + len(p.image()) == LOAD + 18
    return p.data(text)


def arith():
    p = Prog()
    p.ins("moveq #$5,d1", 0x7205)
    p.ins("moveq #$7,d2", 0x7407)
    p.ins("add.l d2,d1", 0xD282)
    p.ins("mulu.w d2,d1", 0xC2C2)
    p.ins("move.l #$64,d3", 0x263C, L(100))
    p.ins("sub.l d1,d3", 0x9681)
    p.ins("moveq #$0,d4", 0x7800)
    p.ins("moveq #$a,d5", 0x7A0A)
    p.ins("add.l d5,d4", 0xD885)
    p.ins("subq.l #$1,d5", 0x5385)
    p.ins("bne $1014", 0x66FA)
    p.ins("move.l #$deadbeef,d6", 0x2C3C, L(0xDEADBEEF))
    p.ins("move.l d6,-(a7)", 0x2F06)
    p.ins("move.w #$1234,-(a7)", 0x3F3C, 0x1234)
    p.ins("move.w (a7)+,d7", 0x3E1F)
    p.ins("movea.l (a7)+,a2", 0x245F)
    p.ins("bsr $102e", 0x6102)
    p.ins("bra $1034", 0x6006)
    p.ins("movea.w #$2a,a3", 0x367C, 0x002A)
    p.ins("rts", 0x4E75)
    p.ins("moveq #$2,d0", 0x7002)
    p.ins("suba.l a0,a0", 0x91C8)
    p.ins("trap #$0", 0x4E40)
    return p


def flags():
    """N, Z, C, V and X, each read back with Scc or ADDX."""
    p = Prog()
    p.ins("moveq #-$1,d1", 0x72FF)
    p.ins("smi d2", 0x5BC2)
    p.ins("move.l #$ffffffff,d3", 0x263C, L(0xFFFFFFFF))
    p.ins("addq.l #$1,d3", 0x5283)
    p.ins("scs d4", 0x55C4)
    p.ins("seq d5", 0x57C5)
    p.ins("move.l #$7fffffff,d6", 0x2C3C, L(0x7FFFFFFF))
    p.ins("addq.l #$1,d6", 0x5286)
    p.ins("svs d7", 0x59C7)
    p.ins("scs d3", 0x55C3)
    p.ins("move.l #$ffffffff,d6", 0x2C3C, L(0xFFFFFFFF))
    p.ins("addq.l #$1,d6", 0x5286)
    p.ins("moveq #$0,d0", 0x7000)
    p.ins("addx.l d0,d6", 0xDD80)
    p.ins("moveq #$2,d0", 0x7002)
    p.ins("suba.l a0,a0", 0x91C8)
    p.ins("trap #$0", 0x4E40)
    return p


def prog(*ins):
    p = Prog()
    for text, *words in ins:
        p.ins(text, *words)
    return p


def aset(addr):
    return ("movea.l #$%x,a0" % addr, 0x207C, L(addr))


EXIT = [("moveq #$2,d0", 0x7002), ("trap #$0", 0x4E40)]


def guests():
    g = {
        "hello": say(LOAD + 18, b"hello m68k\n"),
        "alias": say(0x10000000 | (LOAD + 18), b"alias\n"),
        "arith": arith(),
        "flags": flags(),
        "exit7": prog(("moveq #$2,d0", 0x7002), ("movea.w #$7,a0", 0x307C, 0x0007), ("trap #$0", 0x4E40)),
        "maskrw": prog(aset(0x10001012), ("move.b (a0),d1", 0x1210), aset(0x10002000), ("move.b d1,(a0)", 0x1081), *EXIT),
        "hang": prog(("bra $1000", 0x60FE)),
        "badcall": prog(("moveq #$9,d0", 0x7009), ("trap #$0", 0x4E40)),
        "addrerr": prog(aset(0x2001), ("move.w (a0),d1", 0x3210), *EXIT),
        "oob_read": prog(aset(0x100000), ("move.b (a0),d1", 0x1210), *EXIT),
        "oob_write": prog(aset(0x100000), ("move.b d1,(a0)", 0x1081), *EXIT),
        "oob_straddle": prog(aset(0xFFFFE), ("move.l (a0),d1", 0x2210), *EXIT),
        "badwrite": prog(("moveq #$1,d0", 0x7001), aset(0xFFFFA), ("moveq #$64,d1", 0x7264), ("trap #$0", 0x4E40)),
        "neglen": prog(("moveq #$1,d0", 0x7001), aset(0x1000), ("moveq #-$1,d1", 0x72FF), ("trap #$0", 0x4E40)),
        "badtrap": prog(("moveq #$0,d1", 0x7200), ("trap #$1", 0x4E41)),
    }
    return g


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    for name, p in guests().items():
        with open(os.path.join(out, name + ".bin"), "wb") as f:
            f.write(p.image())
        with open(os.path.join(out, name + ".lst"), "w") as f:
            f.write(p.listing())


if __name__ == "__main__":
    main()

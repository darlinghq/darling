#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel
"""Writes a PowerPC PEF application that uses Open Transport's UDP endpoints over loopback, with the imports a classic program has:
OTClientUtilLib, OTClientLib, OTInetClientLib. It stores one word for each step and writes the words to file 1; check_ot_udp_pef.sh
says what each must be. The PEF layout follows "Mac OS Runtime Architectures", chapter 8; the instruction words are our own encodings.

usage: gen_pef.py OUTFILE
"""
import struct
import sys

# The words of the result table, in order
RESULTS = ("init cfg_a ep_a err_a cfg_b ep_b err_b nonblock_a nonblock_b opt_set opt_flags opt_get opt_value bind_b bind_a port_a "
           "empty look_empty resolve resolved_port send polls look_data receive length word sender_host sender_port "
           "send_long receive_part part_length part_flags receive_rest rest_length rest_flags rest_addr_length receive_after "
           "uderr busy busy_port notify_install notify_async notify_bind notify_code interface interface_address unbind_a unbind_b close_a close_b close_ot").split()

PORT = 27963        # endpoint B; the program runs in its own network namespace or nothing else uses the port
LONG = 100          # the datagram that is longer than the first buffer
PART = 10

LIBRARIES = (
    ("InterfaceLib", ("write",)),
    ("OTClientUtilLib", ("InitOpenTransportPriv", "OTCreateConfiguration", "CloseOpenTransportPriv", "OTExitPatchPriv")),
    ("OTClientLib", ("OTOpenEndpointPriv", "OTCloseProviderPriv", "OTOptionManagement", "OTSetNonBlocking", "OTBind", "OTUnbind",
                     "OTSndUData", "OTRcvUData", "OTRcvUDErr", "OTLook", "OTResolveAddress",
                     "OTInstallNotifier", "OTSetAsynchronous")),
    ("OTInetClientLib", ("OTInetGetInterfaceInfo", "OTInitDNSAddress")),
)
IMPORTS = [name for _, names in LIBRARIES for name in names]

# the data section: the transition vector of main, the import slots, the result table, then the program's variables
data_top = 8 + 4 * len(IMPORTS)
OUT = data_top
data_top += 4 * len(RESULTS)
initial = {}


def var(size, content=b""):
    global data_top
    at = data_top
    data_top += (size + 3) & ~3
    if content:
        initial[at] = content
    return at


UDP = var(4, b"udp\0")
HOST_PORT = var(20, b"127.0.0.1:%d\0" % PORT)
HELLO = var(8, b"hello")
LONG_DATA = var(LONG, bytes(range(LONG)))
DNS = var(260)                       # DNSAddress: type, 256 bytes of name
RESOLVE_REQ = var(16)                # TBind: TNetbuf addr {maxlen, len, buf}, qlen
RESOLVE_RET = var(16)
RESOLVED = var(16)                   # InetAddress
BIND_B = var(16)
BIND_B_ADDR = var(16, struct.pack(">HHI", 2, PORT, 0))
BIND_A = var(16)
BIND_A_ADDR = var(16, struct.pack(">HHI", 2, 0, 0))
BIND_RET = var(16)
BIND_RET_ADDR = var(16)
OPT = var(20, struct.pack(">IIIII", 20, 0, 0x20, 0, 1))   # TOption: len, level INET_IP, name kIP_BROADCAST, status, value
OPT_RET = var(32)
OPT_REQ = var(16)                    # TOptMgmt: TNetbuf opt, flags
OPT_ANS = var(16)
UNIT = var(36)                       # TUnitData: addr, opt, udata
FLAGS = var(4)
BUF = var(128)
FROM = var(16)
ERR = var(4)
INFO = var(552)                      # InetInterfaceInfo
UDERR = var(32)
VECTOR = var(8)                      # the notifier's transition vector, made at run time

REG_EP_A, REG_EP_B = 31, 30


class Assembler:
    def __init__(self):
        self.words, self.labels, self.fixups = [], {}, []

    def emit(self, word):
        self.words.append(word & 0xFFFFFFFF)

    def d(self, op, rt, ra, value):
        self.emit(op << 26 | rt << 21 | ra << 16 | (value & 0xFFFF))

    def li(self, reg, value):
        if -0x8000 <= value < 0x8000:
            self.d(14, reg, 0, value)
        else:
            self.d(15, reg, 0, value >> 16)
            self.d(24, reg, reg, value)

    def address(self, reg, at):
        self.d(14, reg, 2, at)

    def lwz(self, reg, at, base=2):
        self.d(32, reg, base, at)

    def stw(self, reg, at, base=2):
        self.d(36, reg, base, at)

    def put(self, at, value):
        self.li(12, value)
        self.stw(12, at)

    def point(self, at, to):
        self.address(12, to)
        self.stw(12, at)

    def netbuf(self, at, maxlen, length, buf):
        self.put(at, maxlen)
        self.put(at + 4, length)
        self.point(at + 8, buf)

    def label(self, name):
        self.labels[name] = len(self.words)

    def branch(self, word, name):
        self.fixups.append((len(self.words), name))
        self.emit(word)

    def call(self, name, args=(), result=None):
        """args: ('i', number), ('a', variable), ('m', variable: its word), ('r', register)"""
        for i, (kind, value) in enumerate(args):
            reg = 3 + i
            if kind == "i":
                self.li(reg, value)
            elif kind == "a":
                self.address(reg, value)
            elif kind == "m":
                self.lwz(reg, value)
            else:
                self.emit(31 << 26 | value << 21 | reg << 16 | value << 11 | 444 << 1)  # mr
        self.lwz(12, 8 + 4 * IMPORTS.index(name))
        self.lwz(0, 0, 12)
        self.lwz(2, 4, 12)
        self.emit(0x7C0903A6)  # mtctr r0
        self.emit(0x4E800421)  # bctrl
        self.lwz(2, 20, 1)
        if result is not None:
            self.result(3, result)

    def result(self, reg, name):
        self.stw(reg, OUT + 4 * RESULTS.index(name))

    def copy(self, at, name, size=4):
        self.d({4: 32, 2: 40}[size], 3, 2, at)  # lwz or lhz
        self.result(3, name)

    def finish(self):
        for at, name in self.fixups:
            offset = 4 * (self.labels[name] - at)
            self.words[at] |= offset & 0xFFFC
        return b"".join(struct.pack(">I", w) for w in self.words)


def program():
    a = Assembler()
    a.emit(0x7C0802A6)                       # mflr r0
    a.d(36, 0, 1, 8)
    a.d(37, 1, 1, -64)
    a.stw(2, 20, 1)

    a.call("InitOpenTransportPriv", result="init")
    for which, reg in (("a", REG_EP_A), ("b", REG_EP_B)):
        a.call("OTCreateConfiguration", [("a", UDP)], "cfg_" + which)
        a.d(32, 3, 2, OUT + 4 * RESULTS.index("cfg_" + which))
        a.li(4, 0)
        a.li(5, 0)
        a.address(6, ERR)
        a.call("OTOpenEndpointPriv", result="ep_" + which)
        a.d(14, reg, 3, 0)                   # keep the endpoint
        a.copy(ERR, "err_" + which)
    a.call("OTSetNonBlocking", [("r", REG_EP_A)], "nonblock_a")
    a.call("OTSetNonBlocking", [("r", REG_EP_B)], "nonblock_b")

    # broadcast on, then read back
    a.netbuf(OPT_REQ, 20, 20, OPT)
    a.put(OPT_REQ + 12, 0x0004)              # T_NEGOTIATE
    a.netbuf(OPT_ANS, 32, 0, OPT_RET)
    a.call("OTOptionManagement", [("r", REG_EP_A), ("a", OPT_REQ), ("a", OPT_ANS)], "opt_set")
    a.copy(OPT_ANS + 12, "opt_flags")
    a.put(OPT_REQ + 12, 0x0080)              # T_CURRENT
    a.put(OPT + 16, 0)
    a.call("OTOptionManagement", [("r", REG_EP_A), ("a", OPT_REQ), ("a", OPT_ANS)], "opt_get")
    a.copy(OPT_RET + 16, "opt_value")

    a.netbuf(BIND_B, 16, 16, BIND_B_ADDR)
    a.put(BIND_B + 12, 0)
    a.netbuf(BIND_RET, 16, 0, BIND_RET_ADDR)
    a.call("OTBind", [("r", REG_EP_B), ("a", BIND_B), ("a", BIND_RET)], "bind_b")
    a.netbuf(BIND_A, 16, 16, BIND_A_ADDR)
    a.put(BIND_A + 12, 0)
    a.netbuf(BIND_RET, 16, 0, BIND_RET_ADDR)
    a.call("OTBind", [("r", REG_EP_A), ("a", BIND_A), ("a", BIND_RET)], "bind_a")
    a.copy(BIND_RET_ADDR + 2, "port_a", 2)

    def receive(result, maxlen, address=True):
        a.netbuf(UNIT, 16 if address else 0, 0, FROM)
        a.netbuf(UNIT + 12, 0, 0, BUF)
        a.netbuf(UNIT + 24, maxlen, 0, BUF)
        a.put(FLAGS, 0x7F)
        a.call("OTRcvUData", [("r", REG_EP_B), ("a", UNIT), ("a", FLAGS)], result)

    receive("empty", 64)
    a.call("OTLook", [("r", REG_EP_B)], "look_empty")

    a.call("OTInitDNSAddress", [("a", DNS), ("a", HOST_PORT)])
    a.netbuf(RESOLVE_REQ, 260, 2 + 15, DNS)  # the type and "127.0.0.1:27963"
    a.netbuf(RESOLVE_RET, 16, 0, RESOLVED)
    a.call("OTResolveAddress", [("r", REG_EP_A), ("a", RESOLVE_REQ), ("a", RESOLVE_RET), ("i", 5000)], "resolve")
    a.copy(RESOLVED + 2, "resolved_port", 2)

    def send(result, data, length):
        a.netbuf(UNIT, 260, 2 + 15, DNS)
        a.netbuf(UNIT + 12, 0, 0, BUF)
        a.netbuf(UNIT + 24, length, length, data)
        a.call("OTSndUData", [("r", REG_EP_A), ("a", UNIT)], result)

    def wait(name):
        """OTLook until it says T_DATA, at most 2000000 times"""
        a.li(29, 0)
        a.label(name)
        a.call("OTLook", [("r", REG_EP_B)], "look_data")
        a.d(14, 29, 29, 1)
        a.result(29, "polls")
        a.d(11, 0, 3, 4)                     # cmpwi r3, T_DATA
        a.branch(0x41820000, name + "_done")  # beq
        a.li(12, 2000000)
        a.emit(31 << 26 | 29 << 16 | 12 << 11)  # cmpw r29, r12
        a.branch(0x41800000, name)           # blt
        a.label(name + "_done")

    send("send", HELLO, 5)
    wait("first")
    receive("receive", 64)
    a.copy(UNIT + 28, "length")
    a.copy(BUF, "word")
    a.copy(FROM + 4, "sender_host")
    a.copy(FROM + 2, "sender_port", 2)

    send("send_long", LONG_DATA, LONG)
    wait("long")
    receive("receive_part", PART)
    a.copy(UNIT + 28, "part_length")
    a.copy(FLAGS, "part_flags")
    receive("receive_rest", 128)
    a.copy(UNIT + 28, "rest_length")
    a.copy(FLAGS, "rest_flags")
    a.copy(UNIT + 4, "rest_addr_length")
    receive("receive_after", 64)

    a.call("OTRcvUDErr", [("r", REG_EP_B), ("a", UDERR)], "uderr")

    # a second endpoint asks for the port that B has
    a.call("OTCreateConfiguration", [("a", UDP)])
    a.li(4, 0)
    a.li(5, 0)
    a.address(6, ERR)
    a.call("OTOpenEndpointPriv")
    a.d(14, 28, 3, 0)
    a.netbuf(BIND_RET, 16, 0, BIND_RET_ADDR)
    a.put(BIND_RET_ADDR, 0)
    a.call("OTBind", [("r", 28), ("a", BIND_B), ("a", BIND_RET)], "busy")
    a.copy(BIND_RET_ADDR + 2, "busy_port", 2)
    # a notifier given as the transition vector a PowerPC compiler gives for a function: the endpoint that found the port busy
    # binds to any port asynchronously, and the notifier keeps the event's code
    a.lwz(3, 0)                              # main's code address
    offset_at = len(a.words)
    a.d(14, 3, 3, 0)                         # plus the notifier's offset, set below
    a.stw(3, VECTOR)
    a.stw(2, VECTOR + 4)
    a.call("OTInstallNotifier", [("r", 28), ("a", VECTOR), ("i", 0)], "notify_install")
    a.call("OTSetAsynchronous", [("r", 28)], "notify_async")
    a.call("OTBind", [("r", 28), ("i", 0), ("i", 0)], "notify_bind")
    a.li(29, 0)
    a.label("notified")
    a.call("OTLook", [("r", REG_EP_B)])      # any call, to pass the time
    a.d(14, 29, 29, 1)
    a.lwz(3, OUT + 4 * RESULTS.index("notify_code"))
    a.d(11, 0, 3, 0)
    a.branch(0x40820000, "notified_done")    # bne
    a.li(12, 2000000)
    a.emit(31 << 26 | 29 << 16 | 12 << 11)
    a.branch(0x41800000, "notified")
    a.label("notified_done")
    a.call("OTCloseProviderPriv", [("r", 28)])

    a.call("OTInetGetInterfaceInfo", [("a", INFO), ("i", -1)], "interface")
    a.copy(INFO, "interface_address")

    a.call("OTUnbind", [("r", REG_EP_A)], "unbind_a")
    a.call("OTUnbind", [("r", REG_EP_B)], "unbind_b")
    a.call("OTCloseProviderPriv", [("r", REG_EP_A)], "close_a")
    a.call("OTCloseProviderPriv", [("r", REG_EP_B)], "close_b")
    a.call("CloseOpenTransportPriv", result="close_ot")
    a.call("OTExitPatchPriv")

    a.call("write", [("i", 1), ("a", OUT), ("i", 4 * len(RESULTS))])
    a.li(3, 0)
    a.d(14, 1, 1, 64)
    a.d(32, 0, 1, 8)
    a.emit(0x7C0803A6)
    a.emit(0x4E800020)
    # void notifier(void *context, OTEventCode code, OTResult result, void *cookie)
    a.words[offset_at] |= (4 * len(a.words)) & 0xFFFF
    a.stw(4, OUT + 4 * RESULTS.index("notify_code"))
    a.emit(0x4E800020)
    return a.finish()


def container():
    code = program()
    data = bytearray(data_top)
    for at, content in initial.items():
        data[at:at + len(content)] = content
    # relocations: the vector of main (code, data), then the import slots
    relocs = struct.pack(">HH", 0x23 << 9 | 0, 0x25 << 9 | (len(IMPORTS) - 1))
    strings, name_at = b"", {}
    for name in [library for library, _ in LIBRARIES] + IMPORTS:
        name_at[name] = len(strings)
        strings += name.encode() + b"\0"
    strings += bytes(-len(strings) % 4)
    libs_at = 56
    syms_at = libs_at + 24 * len(LIBRARIES)
    rh_at = syms_at + 4 * len(IMPORTS)
    reloc_at = rh_at + 12
    strings_at = reloc_at + len(relocs)
    hash_at = strings_at + len(strings)
    header = struct.pack(">iIiIiIIIIIIIII", 1, 0, -1, 0, -1, 0, len(LIBRARIES), len(IMPORTS), 1, reloc_at, strings_at, hash_at, 0, 0)
    libraries, first = b"", 0
    for library, names in LIBRARIES:
        libraries += struct.pack(">IIIIIBBH", name_at[library], 0, 0, len(names), first, 0, 0, 0)
        first += len(names)
    symbols = b"".join(struct.pack(">I", 2 << 24 | name_at[name]) for name in IMPORTS)
    reloc_header = struct.pack(">HHII", 1, 0, len(relocs) // 2, 0)
    loader = header + libraries + symbols + reloc_header + relocs + strings + struct.pack(">I", 0)

    code_at = 128
    data_at = code_at + len(code)
    loader_at = data_at + len(data)

    def section(kind, share, total, unpacked, packed, at):
        return struct.pack(">iIIIIIBBBB", -1, 0, total, unpacked, packed, at, kind, share, 2, 0)

    blob = b"Joy!peffpwpc" + struct.pack(">IIIIIHHI", 1, 0, 0, 0, 0, 3, 2, 0)
    blob += section(0, 4, len(code), len(code), len(code), code_at)
    blob += section(1, 1, len(data), len(data), len(data), data_at)
    blob += section(4, 4, 0, 0, len(loader), loader_at)
    blob += bytes(code_at - len(blob)) + code + bytes(data) + loader
    return blob


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "wb") as out:
        out.write(container())

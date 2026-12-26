#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Rewrites a static arm64 Mach-O into the shape dyld accepts: LC_MAIN for LC_UNIXTHREAD, plus empty LC_DYLD_INFO_ONLY and LC_DYSYMTAB.
Usage: mkguest.py FILE (rewritten in place)."""
import struct, sys

LC_SEGMENT_64, LC_UNIXTHREAD, LC_DYSYMTAB, LC_DYLD_INFO_ONLY, LC_MAIN = 0x19, 0x5, 0xB, 0x80000022, 0x80000028
CHAINED = 0x80000034

b = bytearray(open(sys.argv[1], "rb").read())
magic, cputype, _, _, ncmds, sizeofcmds, _, _ = struct.unpack_from("<8I", b, 0)
assert magic == 0xFEEDFACF and cputype == 0x0100000C, "arm64 Mach-O expected"
cmds, off, text_vmaddr, linkedit_off, first_sect, pc = [], 32, None, None, None, None
assert 32 + sizeofcmds <= len(b), "load commands run past the end of the file"
for _ in range(ncmds):
    assert off + 8 <= 32 + sizeofcmds, "truncated load command list"
    cmd, size = struct.unpack_from("<2I", b, off)
    assert size >= 8 and off + size <= 32 + sizeofcmds, "bad load command size"
    assert cmd not in (LC_DYLD_INFO_ONLY, CHAINED, LC_MAIN, LC_DYSYMTAB), "already in dyld form"
    if cmd == LC_SEGMENT_64:
        name = bytes(b[off + 8:off + 24]).rstrip(b"\0")
        vmaddr, _, fileoff = struct.unpack_from("<3Q", b, off + 24)
        if name == b"__TEXT":
            assert fileoff == 0, "__TEXT must start at file offset 0"
            text_vmaddr = vmaddr
            nsects = struct.unpack_from("<I", b, off + 64)[0]
            for i in range(nsects):
                so = struct.unpack_from("<I", b, off + 72 + 80 * i + 48)[0]
                if so and (first_sect is None or so < first_sect):
                    first_sect = so
        if name == b"__LINKEDIT":
            linkedit_off = fileoff
    if cmd == LC_UNIXTHREAD:
        assert struct.unpack_from("<2I", b, off + 8) == (6, 68), "ARM_THREAD_STATE64 expected"
        pc = struct.unpack_from("<Q", b, off + 16 + 8 * 32)[0]
    else:
        cmds.append(bytes(b[off:off + size]))
    off += size
assert pc is not None, "no LC_UNIXTHREAD: link with -static"
assert text_vmaddr is not None and linkedit_off is not None and first_sect, "unexpected layout"
cmds.append(struct.pack("<2I2Q", LC_MAIN, 24, pc - text_vmaddr, 0))
cmds.append(struct.pack("<2I10I", LC_DYLD_INFO_ONLY, 48, *([linkedit_off, 0] * 5)))
cmds.append(struct.pack("<2I18I", LC_DYSYMTAB, 80, *([0] * 18)))
blob = b"".join(cmds)
assert 32 + len(blob) <= first_sect, "no header slack: link with -Wl,-headerpad,0x200"
b[32:32 + len(blob)] = blob
b[32 + len(blob):first_sect] = bytes(first_sect - 32 - len(blob))
struct.pack_into("<2I", b, 16, len(cmds), len(blob))
open(sys.argv[1], "wb").write(b)

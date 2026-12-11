# SPDX-License-Identifier: GPL-3.0-only
# strip_dep.py FILE NAME: remove the LC_LOAD_DYLIB for NAME from a thin arm64 Mach-O (see build.sh).
# Refuses on binds (ordinals would shift), on weak/reexport/upward forms of NAME and on bad sizes.
import struct, sys

def die(msg):
    sys.exit('strip_dep: ' + msg)

path, name = sys.argv[1], sys.argv[2].encode()
d = bytearray(open(path, 'rb').read())
if len(d) < 32: die('file too short')
magic, _, _, _, ncmds, sizeofcmds, _, _ = struct.unpack_from('<8I', d, 0)
if magic != 0xfeedfacf: die('not a thin 64-bit Mach-O')
off, end, kept, dropped = 32, 32 + sizeofcmds, bytearray(), 0
if end > len(d): die('load commands extend past the file')
for _ in range(ncmds):
    if off + 8 > end: die('truncated load command header')
    cmd, size = struct.unpack_from('<2I', d, off)
    if size < 8 or off + size > end: die('bad load command size')
    body = d[off:off + size]
    if cmd in (0x22, 0x80000022):  # dyld info: (offset, size) pairs rebase, bind, weak, lazy, export
        if size < 48 or any(struct.unpack_from('<I', body, o)[0] for o in (20, 28, 36)): die('image has binds')
    if cmd in (0xc, 0x80000018, 0x8000001f, 0x80000023):  # load, weak, reexport, upward dylib
        nameoff = struct.unpack_from('<I', body, 8)[0] if size >= 12 else size
        if not 24 <= nameoff < size: die('bad dylib name offset')
        if body[nameoff:].split(b'\0')[0] == name:
            if cmd != 0xc: die('dependency on %s is not a plain LC_LOAD_DYLIB (%#x)' % (name.decode(), cmd))
            dropped += 1
            off += size
            continue
    kept += body
    off += size
if dropped != 1: die('expected exactly one dependency on %s, found %d' % (name.decode(), dropped))
struct.pack_into('<2I', d, 16, ncmds - 1, len(kept))
d[32:end] = bytes(kept) + bytes(end - 32 - len(kept))
open(path, 'wb').write(d)

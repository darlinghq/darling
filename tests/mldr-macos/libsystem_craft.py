# SPDX-License-Identifier: GPL-3.0-only
# libsystem_craft.py IN OUT: copy a thin Mach-O (32- or 64-bit) with its first LC_LOAD_DYLIB listed twice (needs header padding).
import struct, sys
d = bytearray(open(sys.argv[1], 'rb').read())
ncmds, sizeofcmds = struct.unpack_from('<2I', d, 16)
hdr = 32 if d[3] == 0xfe and d[0] == 0xcf else 28 # MH_MAGIC_64 or the 28-byte 32-bit header
off = hdr
for _ in range(ncmds):
    cmd, size = struct.unpack_from('<2I', d, off)
    if cmd == 0xc: break
    off += size
else:
    sys.exit('no LC_LOAD_DYLIB')
end = hdr + sizeofcmds
assert not any(d[end:end + size]), 'no header padding'
d[off + size:end + size] = d[off:end]
struct.pack_into('<2I', d, 16, ncmds + 1, sizeofcmds + size)
open(sys.argv[2], 'wb').write(d)

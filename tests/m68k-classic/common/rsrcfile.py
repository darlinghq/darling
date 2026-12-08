# SPDX-License-Identifier: GPL-3.0-only
"""Reads a Mac OS resource file (a resource fork stored as a plain file), independently of Rez and of Darling's
Resource Manager. Format: Inside Macintosh: More Macintosh Toolbox, "Resource Manager", "Format of a Resource File": a
16-byte header (data offset, map offset, data length, map length), the resource data (each resource a 4-byte length
and its bytes), and the map (a copy of the header, the file reference and attribute words, the offsets of the type
list and the name list, then the type list and the reference lists)."""
import struct


class Fail(Exception):
    pass


def need(cond, msg):
    if not cond:
        raise Fail(msg)


def parse(blob):
    """Returns {(type, id): (file offset of the data, data)} for every resource in blob. Duplicates and overruns fail."""
    need(len(blob) >= 28, "resource file shorter than a header and a map")
    data_off, map_off, data_len, map_len = struct.unpack(">4I", blob[:16])
    need(data_off >= 16, "data offset %d overlaps the header" % data_off)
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

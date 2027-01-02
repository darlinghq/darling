#!/usr/bin/env python3
# This file is part of Darling.
# Copyright (C) 2026 Lubos Dolezel
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes the resource file of the generic scripting component: the 'thng'
resource by which the Component Manager registers it, and the resources it names.

usage: component_rsrc.py OUT

The resource file format is that of Inside Macintosh, Volume I, The Resource
Manager ("Format of a Resource File"): a 256-byte header, the resource data (each
resource a 4-byte length and its bytes), then the resource map. The 'thng' layout
is the extended component resource of Inside Macintosh: More Macintosh Toolbox,
chapter 6 (Component Manager), with one platform entry per Darling architecture.
"""
import struct
import sys


def fourcc(s):
    assert len(s) == 4
    return struct.unpack(">I", s.encode("mac_roman"))[0]


def pstring(s):
    b = s.encode("mac_roman")
    return bytes([len(b)]) + b


# The component: the generic OSA scripting component (OSA.h, OSAGeneric.h)
COMPONENT_TYPE = "osa "          # kOSAComponentType
COMPONENT_SUBTYPE = "scpt"       # kOSAGenericScriptingComponentSubtype
MANUFACTURER = "appl"            # kAppleManufacturer (Components.h)

# Component flags: the OSA feature flags of the calls the component answers
kOSASupportsCompiling = 0x0002
kOSASupportsGetSource = 0x0004
kOSASupportsAECoercion = 0x0008
kOSASupportsAESending = 0x0010
kOSASupportsConvenience = 0x0040
kOSASupportsEventHandling = 0x0100
FLAGS = (kOSASupportsCompiling | kOSASupportsGetSource | kOSASupportsAECoercion
         | kOSASupportsAESending | kOSASupportsConvenience
         | kOSASupportsEventHandling)

VERSION = 0x00010000
componentHasMultiplePlatforms = 8

# Components.h platform types
PLATFORMS = [
    5,  # platformPowerPCNativeEntryPoint
    8,  # platformX86_64NativeEntryPoint
    6,  # platformIA32NativeEntryPoint
    9,  # platformARM64NativeEntryPoint
]

NAME_ID, INFO_ID, ENTRY_ID, THNG_ID = 128, 129, 128, 128
ENTRY_POINT = "GenericScriptingComponentDispatch"


def thng():
    b = struct.pack(">IIIII", fourcc(COMPONENT_TYPE), fourcc(COMPONENT_SUBTYPE), fourcc(MANUFACTURER), FLAGS, 0)
    b += struct.pack(">Ih", 0, 0)                          # no classic code resource
    b += struct.pack(">Ih", fourcc("STR "), NAME_ID)       # name
    b += struct.pack(">Ih", fourcc("STR "), INFO_ID)       # information string
    b += struct.pack(">Ih", 0, 0)                          # no icon
    b += struct.pack(">IIh", VERSION, componentHasMultiplePlatforms, 0)
    b += struct.pack(">I", len(PLATFORMS))
    for platform in PLATFORMS:
        b += struct.pack(">IIhh", FLAGS, fourcc("dlle"), ENTRY_ID, platform)
    return b


def resource_file(resources):
    """resources: list of (type, id, bytes), written in that order."""
    data = b""
    offsets = []
    for _, _, payload in resources:
        offsets.append(len(data))
        data += struct.pack(">I", len(payload)) + payload

    types = []
    for rtype, _, _ in resources:
        if rtype not in types:
            types.append(rtype)

    type_list = struct.pack(">h", len(types) - 1)
    refs = b""
    ref_base = 2 + 8 * len(types)  # offset of the first reference list from the type list
    for rtype in types:
        members = [i for i, r in enumerate(resources) if r[0] == rtype]
        type_list += struct.pack(">Ihh", fourcc(rtype), len(members) - 1, ref_base + len(refs))
        for i in members:
            refs += struct.pack(">hhII", resources[i][1], -1, offsets[i] & 0xFFFFFF, 0)

    header_size = 256
    map_header = 16 + 4 + 2 + 2 + 2 + 2
    type_list_offset = map_header
    name_list_offset = map_header + len(type_list) + len(refs)
    map_len = name_list_offset
    header = struct.pack(">IIII", header_size, header_size + len(data), len(data), map_len)
    resmap = header + struct.pack(">IhHhh", 0, 0, 0, type_list_offset, name_list_offset) + type_list + refs
    return header + bytes(header_size - len(header)) + data + resmap


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    resources = [
        ("thng", THNG_ID, thng()),
        ("STR ", NAME_ID, pstring("Generic Scripting System")),
        ("STR ", INFO_ID, pstring("The generic scripting component")),
        ("dlle", ENTRY_ID, ENTRY_POINT.encode("ascii") + b"\0"),
    ]
    with open(sys.argv[1], "wb") as f:
        f.write(resource_file(resources))


if __name__ == "__main__":
    main()

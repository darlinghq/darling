# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Lubos Dolezel

"""Remove XAT from the pinned Apple-generated hello-raw.aar extraction fixture."""

import argparse
import hashlib
from pathlib import Path
import struct


def project(source):
    digest = "30688224e72326117775ebb29b5839d84aeeb83eb62f8e671354e7e427a1c1e9"
    if hashlib.sha256(source).hexdigest() != digest:
        raise ValueError("expected applearchive-cleanroom 4229d4a8 hello-raw.aar")

    result = bytearray()
    for start, end in ((0, 118), (118, 310), (310, 2445)):
        header = struct.unpack_from("<H", source, start + 4)[0]
        xat_field = start + header - 6
        if source[xat_field:xat_field + 6] != b"XATA\x24\0":
            raise ValueError("expected a 36-byte XAT blob as the last field")
        result.extend(b"AA01" + struct.pack("<H", header - 6))
        result.extend(source[start + 6:xat_field])
        result.extend(source[start + header:end - 36])

    # The published pbz framing stores payload bytes when both sizes match.
    return b"pbze" + struct.pack(">QQQ", 4 * 1024 * 1024, len(result), len(result)) + result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    args.output.write_bytes(project(args.source.read_bytes()))

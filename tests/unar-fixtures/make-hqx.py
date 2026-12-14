#!/usr/bin/env python3
# Copyright (C) 2026 Lubos Dolezel
#
# Writes the BinHex 4.0 test archives of tests/unar.sh: classic Mac files with a data fork, a resource
# fork, a type and a creator. BinHex 4.0 is specified in RFC 1741 (the format is: header with name,
# type, creator, flags and fork lengths, then both forks, each followed by a CRC-16/XMODEM; the bytes
# are run-length compressed with 0x90 as the marker and written in a 6-bit alphabet).
#
# Usage: make-hqx.py <output-directory>
import os
import sys

ALPHABET = '!"#$%&\'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr'

def crc16(data, crc=0):
    for byte in data + b'\0\0':
        for bit in range(8):
            top = crc & 0x8000
            crc = ((crc << 1) | ((byte >> (7 - bit)) & 1)) & 0xffff
            if top:
                crc ^= 0x1021
    return crc

def rle(data):
    # Only the marker byte needs escaping; no runs are compressed (still valid BinHex).
    return data.replace(b'\x90', b'\x90\x00')

def sixbit(data):
    out = []
    bits = 0
    nbits = 0
    for byte in data:
        bits = (bits << 8) | byte
        nbits += 8
        while nbits >= 6:
            nbits -= 6
            out.append(ALPHABET[(bits >> nbits) & 63])
        bits &= (1 << nbits) - 1
    if nbits:
        out.append(ALPHABET[(bits << (6 - nbits)) & 63])
    return ''.join(out)

def binhex(name, ftype, creator, flags, data, rsrc):
    nameb = name.encode('mac_roman')
    header = bytes([len(nameb)]) + nameb + b'\0' + ftype + creator
    header += flags.to_bytes(2, 'big') + len(data).to_bytes(4, 'big') + len(rsrc).to_bytes(4, 'big')
    body = header + crc16(header).to_bytes(2, 'big')
    body += data + crc16(data).to_bytes(2, 'big')
    body += rsrc + crc16(rsrc).to_bytes(2, 'big')
    text = ':' + sixbit(rle(body)) + ':'
    lines = [text[i:i + 64] for i in range(0, len(text), 64)]
    return ('(This file must be converted with BinHex 4.0)\r' + '\r'.join(lines) + '\r').encode('ascii')

def main(outdir):
    os.makedirs(outdir, exist_ok=True)
    # Both forks: a data fork of text and a resource fork of 300 bytes that includes the marker byte
    rsrc = bytes((i * 7 + 0x90 * (i % 5 == 0)) & 0xff for i in range(300))
    open(os.path.join(outdir, 'both.hqx'), 'wb').write(
        binhex('Both Forks', b'TEXT', b'ttxt', 0x0100, b'Hello from the data fork\r', rsrc))
    # An application-like file whose data fork is empty (only a resource fork)
    open(os.path.join(outdir, 'rsrc-only.hqx'), 'wb').write(
        binhex('Rsrc Only', b'APPL', b'TEST', 0, b'', rsrc))

if __name__ == '__main__':
    main(sys.argv[1])

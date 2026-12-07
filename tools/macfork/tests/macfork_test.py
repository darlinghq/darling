#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Host test of macfork: every container it unpacks, and every damaged input it must reject.

usage: macfork_test.py MACFORK containers XATTR_SHIM
       macfork_test.py MACFORK rez REZ

`containers` unpacks containers built here from their public specifications; XATTR_SHIM is the LD_PRELOAD library of
xattr_shim.c, which makes fsetxattr fail the way a filesystem with small or no attributes does. `rez` unpacks the containers that
Rez (src/buildtools/Rez) writes from one .r file and compares them with the fork files Rez writes beside them.

Exit 77 (ctest SKIP, never a pass) when the filesystem of the working directory has no user extended attributes,
which the unpacking needs (the rejection checks still run first), and when REZ is empty or does not exist.
"""
import binascii
import errno
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile

RSRC = "user.com.apple.ResourceFork"
FINF = "user.com.apple.FinderInfo"
failures = []
macfork = None
work = None
shim_path = None


def check(name, ok, detail=""):
    if not ok:
        failures.append(name)
        print("FAIL: %s %s" % (name, detail), file=sys.stderr)


def crc(data):
    return binascii.crc_hqx(data, 0)


def finder(type_, creator, flags=0, v=0, h=0, folder=0, tail=b""):
    return (type_ + creator + struct.pack(">Hhhh", flags, v, h, folder) + tail).ljust(32, b"\0")


def macbinary(name, type_, creator, data, rsrc, version=2, flags=0, v=0, h=0, folder=0, script=0, xflags=0, secondary=0):
    pad = lambda b: b + b"\0" * (-len(b) % 128)
    n = name.encode()
    hdr = bytearray(128)
    hdr[1] = len(n)
    hdr[2:2 + len(n)] = n
    hdr[65:73] = type_ + creator
    hdr[73] = flags >> 8
    hdr[75:81] = struct.pack(">hhh", v, h, folder)
    hdr[83:91] = struct.pack(">II", len(data), len(rsrc))
    if version >= 2:
        hdr[101] = flags & 0xFF
        hdr[120:122] = struct.pack(">H", secondary)
        hdr[122:124] = bytes([129 if version == 2 else 130, 129])
    if version == 3:
        hdr[102:106] = b"mBIN"
        hdr[106] = script
        hdr[107] = xflags
    if version >= 2:
        hdr[124:126] = struct.pack(">H", crc(bytes(hdr[:124])))
    return bytes(hdr) + pad(b"\0" * secondary) + pad(data) + pad(rsrc)


def apple(magic, entries, version=0x00020000):
    """entries: (id, bytes) pairs"""
    off = 26 + 12 * len(entries)
    out = struct.pack(">II16sH", magic, version, b"", len(entries))
    body = b""
    for id_, b in entries:
        out += struct.pack(">III", id_, off + len(body), len(b))
        body += b
    return out + body


def applesingle(data, rsrc, finf, **kw):
    return apple(0x00051600, [(1, data), (2, rsrc), (9, finf)], **kw)


def appledouble(rsrc, finf, **kw):
    return apple(0x00051607, [(2, rsrc), (9, finf)], **kw)


def run(inp, out, args=(), env=None):
    p = subprocess.run([macfork, *args, inp, out], capture_output=True, text=True, env=None if env is None else {**os.environ, **env})
    return p.returncode, p.stdout, p.stderr


def case_dir(name):
    d = os.path.join(work, re.sub(r"\W", "_", name))
    os.mkdir(d)
    return d


def attr(path, name):
    try:
        return os.getxattr(path, name)
    except OSError as e:
        if e.errno == errno.ENODATA:
            return None
        raise


def expect_unpack(name, files, input_name, data, rsrc, finf, args=(), where="xattr", env=None):
    """files: {name: bytes} written to a fresh directory; macfork INPUT out must make out == data, with exactly the
    attribute finf (None: none) and the resource fork rsrc (None: none) in the place `where` says, "xattr" or "sidecar"
    (out.rsrc), and must say which it used."""
    d = case_dir(name)
    for n, b in files.items():
        with open(os.path.join(d, n), "wb") as f:
            f.write(b)
    out = os.path.join(d, "out")
    rc, said, err = run(os.path.join(d, input_name), out, args, env)
    check(name + ": exit status", rc == 0, err)
    if rc != 0:
        return
    side = os.path.exists(out + ".rsrc")
    check(name + ": data fork", open(out, "rb").read() == data)
    check(name + ": resource fork attribute", attr(out, RSRC) == (rsrc if where == "xattr" else None), repr(attr(out, RSRC)))
    check(name + ": sidecar file", side == (rsrc is not None and where == "sidecar"))
    if side:
        check(name + ": sidecar bytes", open(out + ".rsrc", "rb").read() == rsrc)
    use = "none" if rsrc is None else "xattr" if where == "xattr" else "sidecar file " + out + ".rsrc"
    check(name + ": says what it used", "stored as " + use in said, said)
    check(name + ": Finder info attribute", attr(out, FINF) == finf, repr(attr(out, FINF)))
    # the input is left alone
    for n, b in files.items():
        check(name + ": input " + n + " unchanged", open(os.path.join(d, n), "rb").read() == b)


def expect_reject(name, files, input_name, message, args=(), env=None):
    d = case_dir(name)
    for n, b in files.items():
        with open(os.path.join(d, n), "wb") as f:
            f.write(b)
    out = os.path.join(d, "out")
    rc, said, err = run(os.path.join(d, input_name), out, args, env)
    check(name + ": nonzero exit", rc == 1, "exit %d" % rc)
    check(name + ": message", re.search(message, err) is not None, "stderr: %r, wanted %r" % (err, message))
    check(name + ": no output file", not os.path.exists(out) and not os.path.exists(out + ".rsrc"))


DATA = b"data fork \x00\x90\xff of the file\n"
RSRC_FORK = bytes(range(256)) * 3
TYPE, CREATOR = b"APPL", b"ABCD"


def failing_xattrs():
    """filesystems that refuse big or all attributes, by a shim over fsetxattr: it fails with MF_ERRNO above MF_MAX bytes"""
    def shim(errno_, limit):
        return {"LD_PRELOAD": shim_path, "MF_ERRNO": str(errno_), "MF_MAX": str(limit)}

    rsrc = bytes(i % 251 for i in range(600))
    mb = macbinary("m", TYPE, CREATOR, DATA, rsrc)
    fi = finder(TYPE, CREATOR)
    for e in (errno.E2BIG, errno.ENOSPC, errno.ERANGE):
        name = errno.errorcode[e]
        expect_unpack("auto, " + name, {"x": mb}, "x", DATA, rsrc, fi, env=shim(e, 100), where="sidecar")
        expect_reject("xattr only, " + name, {"x": mb}, "x", "cannot set user.com.apple.ResourceFork", ("--rsrc=xattr",), shim(e, 100))
    # no attributes at all is not "too big": an error that says what to do, never a quiet fallback
    # a sidecar would not help there: the Finder info needs attributes anyway, so the message must not suggest one
    expect_reject("auto, EOPNOTSUPP", {"x": mb}, "x", "^(?!.*sidecar).*cannot set user.com.apple.ResourceFork.*Finder info",
                  env=shim(errno.EOPNOTSUPP, 100))
    expect_reject("xattr only, E2BIG suggests the sidecar", {"x": mb}, "x", "cannot set user.com.apple.ResourceFork.*--rsrc=sidecar",
                  ("--rsrc=xattr",), shim(errno.E2BIG, 100))
    expect_unpack("sidecar, attributes up to the Finder info", {"x": mb}, "x", DATA, rsrc, fi, ("--rsrc=sidecar",), "sidecar",
                  shim(errno.EOPNOTSUPP, 100))
    # the Finder info is always an attribute: its failure is not answered with a sidecar, and leaves nothing behind
    small = macbinary("s", TYPE, CREATOR, DATA, b"12345678")  # below the limit, so that only the Finder info fails
    for mode, source in (("auto", small), ("sidecar", mb)):
        expect_reject("Finder info refused, " + mode, {"x": source}, "x", "cannot set user.com.apple.FinderInfo.*whatever --rsrc says",
                      ("--rsrc=" + mode,), shim(errno.EOPNOTSUPP, 10))

    # a close that fails (a write error the filesystem reports late) leaves nothing behind, for either file
    for mode, suffix in (("xattr", "/out"), ("sidecar", "/out"), ("sidecar", "/out.rsrc")):
        expect_reject("close of %s fails, %s" % (suffix, mode), {"x": mb}, "x", "cannot close .*" + re.escape(suffix),
                      ("--rsrc=" + mode,), {"LD_PRELOAD": shim_path, "MF_CLOSE_FAIL": suffix})


def unpacks():
    fi = finder(TYPE, CREATOR, flags=0x2101, v=7, h=-9, folder=-3)
    # MacBinary I carries no low flag byte, and II and III do
    mb1 = macbinary("one", TYPE, CREATOR, DATA, RSRC_FORK, version=1, flags=0x2100, v=7, h=-9, folder=-3)
    expect_unpack("macbinary I", {"x": mb1}, "x", DATA, RSRC_FORK, finder(TYPE, CREATOR, 0x2100, 7, -9, -3))
    mb2 = macbinary("two", TYPE, CREATOR, DATA, RSRC_FORK, flags=0x2101, v=7, h=-9, folder=-3)
    expect_unpack("macbinary II", {"x": mb2}, "x", DATA, RSRC_FORK, fi)
    mb3 = macbinary("three", TYPE, CREATOR, DATA, RSRC_FORK, version=3, flags=0x2101, v=7, h=-9, folder=-3, script=4, xflags=0x80)
    expect_unpack("macbinary III", {"x": mb3}, "x", DATA, RSRC_FORK, fi[:24] + bytes([4, 0x80]) + fi[26:])
    expect_unpack("macbinary secondary header", {"x": macbinary("s", TYPE, CREATOR, DATA, RSRC_FORK, secondary=130)}, "x",
                  DATA, RSRC_FORK, finder(TYPE, CREATOR))
    expect_unpack("macbinary resource fork only", {"x": macbinary("r", TYPE, CREATOR, b"", RSRC_FORK)}, "x", b"", RSRC_FORK,
                  finder(TYPE, CREATOR))
    # an empty resource fork is not an attribute
    expect_unpack("macbinary data fork only", {"x": macbinary("d", TYPE, CREATOR, DATA, b"")}, "x", DATA, None,
                  finder(TYPE, CREATOR))
    # the last fork need not be padded to 128 bytes
    odd = RSRC_FORK[:700]
    full = macbinary("p", TYPE, CREATOR, DATA, odd)
    expect_unpack("macbinary unpadded", {"x": full[:128 + 128 + len(odd)]}, "x", DATA, odd, finder(TYPE, CREATOR))

    expect_unpack("applesingle", {"x": applesingle(DATA, RSRC_FORK, fi)}, "x", DATA, RSRC_FORK, fi)
    expect_unpack("applesingle version 1, 16 byte Finder info",
                  {"x": applesingle(DATA, RSRC_FORK, fi[:16], version=0x00010000)}, "x", DATA, RSRC_FORK, fi[:16] + bytes(16))
    for header in ("._x", "%x"):
        ad = appledouble(RSRC_FORK, fi + b"ATTR extended attributes follow")
        expect_unpack("appledouble " + header + " as input", {header: ad, "x": DATA}, header, DATA, RSRC_FORK, fi)
        expect_unpack("appledouble " + header + " next to the data fork file", {header: ad, "x": DATA}, "x", DATA, RSRC_FORK, fi)

    # MacBinary I without a resource fork needs no padding of the data fork
    mb1d = macbinary("d", TYPE, CREATOR, DATA, b"", version=1)
    expect_unpack("macbinary I, data fork only, unpadded", {"x": mb1d[:128 + len(DATA)]}, "x", DATA, None, finder(TYPE, CREATOR))
    expect_unpack("macbinary I, data fork only, padded", {"x": mb1d}, "x", DATA, None, finder(TYPE, CREATOR))

    # the way out of the ambiguity: the header as INPUT takes the container's bytes as the data fork
    container = macbinary("m", TYPE, CREATOR, DATA, RSRC_FORK)
    expect_unpack("header as INPUT beside a container", {"x.bin": container, "._x.bin": stray_header(fi)}, "._x.bin", container, None, fi)

    # a document that starts like a MacBinary I header, with its AppleDouble header beside it, is a data fork
    doc = bytes([0, 5]) + bytes(300)
    expect_unpack("data fork that looks like MacBinary I, with an AppleDouble header", {"x": doc, "._x": appledouble(RSRC_FORK, fi)},
                  "x", doc, RSRC_FORK, fi)

    # Linux attributes hold 64 KiB at most: auto puts such a fork in OUTPUT.rsrc and says so, xattr refuses it and leaves nothing
    rsrc = bytes(i % 251 for i in range(70000))
    big = macbinary("big", TYPE, CREATOR, DATA, rsrc)
    expect_unpack("resource fork larger than an attribute, auto", {"x": big}, "x", DATA, rsrc, finder(TYPE, CREATOR), where="sidecar")
    expect_reject("resource fork larger than an attribute, xattr", {"x": big}, "x", "cannot set user.com.apple.ResourceFork",
                  ("--rsrc=xattr",))
    expect_unpack("sidecar forced", {"x": mb2}, "x", DATA, RSRC_FORK, fi, ("--rsrc=sidecar",), "sidecar")
    expect_unpack("auto, small fork", {"x": mb2}, "x", DATA, RSRC_FORK, fi, ("--rsrc=auto",))
    expect_unpack("sidecar forced, no resource fork", {"x": macbinary("d", TYPE, CREATOR, DATA, b"")}, "x", DATA, None,
                  finder(TYPE, CREATOR), ("--rsrc=sidecar",), "sidecar")


def macbinary_one_rejects():
    """MacBinary I has no CRC: every fixed field has to hold, or the file is not taken for MacBinary"""
    mb1 = macbinary("one", TYPE, CREATOR, DATA, RSRC_FORK, version=1)
    not_mb = "not a MacBinary|header CRC error"
    for pos in range(99, 128):
        bad = bytearray(mb1)
        bad[pos] = 1
        expect_reject("macbinary I, byte %d is not zero" % pos, {"x": bytes(bad)}, "x", not_mb)
    for what, edit in (("data fork over 0x7FFFFF", lambda b: b.__setitem__(slice(83, 87), struct.pack(">I", 0x800000))),
                       ("resource fork over 0x7FFFFF", lambda b: b.__setitem__(slice(87, 91), struct.pack(">I", 0x800000))),
                       ("a NUL in the name", lambda b: b.__setitem__(2, 0)),
                       ("a colon in the name", lambda b: b.__setitem__(3, ord(":"))),
                       ("a name that is not zero filled", lambda b: b.__setitem__(40, 1))):
        bad = bytearray(mb1)
        edit(bad)
        expect_reject("macbinary I with " + what, {"x": bytes(bad)}, "x", not_mb)
    # the length check itself, with forks that are really that long (the size check alone would not see it)
    huge = macbinary("one", TYPE, CREATOR, bytes(0x800000), b"", version=1)
    expect_reject("macbinary I with a data fork of 0x800000 bytes", {"x": huge}, "x", not_mb)
    expect_reject("macbinary I with bytes after the forks", {"x": mb1 + bytes(128)}, "x", "XMODEM-1K")
    expect_reject("macbinary I cut short", {"x": mb1[:-300]}, "x", "shorter than the header and the forks")
    mb2 = bytearray(macbinary("two", TYPE, CREATOR, DATA, RSRC_FORK))
    mb2[123] = 131  # the oldest reader that understands it
    mb2[124:126] = struct.pack(">H", crc(bytes(mb2[:124])))
    expect_reject("macbinary needing a newer reader", {"x": bytes(mb2)}, "x", "reader of version 131")


def stray_header(fi=None):
    """what macOS writes beside a downloaded file on a volume without forks: Finder info and an ATTR block, no resource fork"""
    return apple(0x00051607, [(9, (fi or bytes(32)) + b"ATTR" + bytes(46))])


def companion_rejects():
    """a container that validates on its own, with an AppleDouble header beside it: which one describes the file is unclear"""
    stray = stray_header()
    unclear = "is an AppleDouble header beside it, so it is not clear which one"
    for what, kind, container in (("MacBinary II", "MacBinary", macbinary("m", TYPE, CREATOR, DATA, RSRC_FORK)),
                                  ("MacBinary III", "MacBinary", macbinary("m", TYPE, CREATOR, DATA, RSRC_FORK, version=3)),
                                  ("MacBinary I", "MacBinary", macbinary("m", TYPE, CREATOR, DATA, RSRC_FORK, version=1)),
                                  ("AppleSingle", "AppleSingle", applesingle(DATA, RSRC_FORK, finder(TYPE, CREATOR)))):
        for header in ("._x.bin", "%x.bin"):
            expect_reject(what + " with " + header, {"x.bin": container, header: stray}, "x.bin",
                          kind + " file and .*" + re.escape(header) + " " + unclear)
        expect_reject(what + ", the message names the way out", {"x.bin": container, "._x.bin": stray}, "x.bin",
                      "move .*\\._x\\.bin away to unpack the " + kind + " file, or name .*\\._x\\.bin as INPUT")


def rejects():
    macbinary_one_rejects()
    companion_rejects()
    fi = finder(TYPE, CREATOR, flags=0x2101)
    mb2 = macbinary("two", TYPE, CREATOR, DATA, RSRC_FORK)
    mb3 = macbinary("three", TYPE, CREATOR, DATA, RSRC_FORK, version=3)
    expect_reject("macbinary truncated in the data fork", {"x": mb2[:128 + 10]}, "x", "truncated.*data fork")
    expect_reject("macbinary truncated in the resource fork", {"x": mb2[:128 + 128 + 100]}, "x", "truncated.*resource fork")
    expect_reject("macbinary truncated header", {"x": mb2[:100]}, "x", "not a MacBinary")
    bad = bytearray(mb2)
    bad[70] ^= 1
    expect_reject("macbinary II header CRC", {"x": bytes(bad)}, "x", "MacBinary header CRC error")
    bad = bytearray(mb3)
    bad[65] ^= 1
    expect_reject("macbinary III header CRC", {"x": bytes(bad)}, "x", "MacBinary header CRC error")
    as_ = applesingle(DATA, RSRC_FORK, fi)
    expect_reject("applesingle truncated", {"x": as_[:-40]}, "x", "truncated")
    twice = apple(0x00051600, [(1, DATA), (2, RSRC_FORK), (2, RSRC_FORK)])
    expect_reject("applesingle two resource forks", {"x": twice}, "x", "two entries with id 2")
    expect_reject("applesingle version", {"x": applesingle(DATA, RSRC_FORK, fi, version=3)}, "x", "unsupported version")
    expect_reject("appledouble missing data fork file", {"._x": appledouble(RSRC_FORK, fi)}, "._x", "does not exist")
    with_data = apple(0x00051607, [(1, DATA), (2, RSRC_FORK)])
    expect_reject("appledouble header with a data fork entry", {"._x": with_data, "x": DATA}, "._x", "data fork entry")
    expect_reject("appledouble header with another name", {"hdr": appledouble(RSRC_FORK, fi), "x": DATA}, "hdr",
                  "named \\._name or %name")
    expect_reject("not a container", {"x": b"just some text\n" * 20}, "x", "not a MacBinary")

    # an existing output is not replaced
    d = case_dir("existing output")
    with open(os.path.join(d, "x"), "wb") as f:
        f.write(mb2)
    with open(os.path.join(d, "out"), "wb") as f:
        f.write(b"precious")
    rc, said, err = run(os.path.join(d, "x"), os.path.join(d, "out"))
    check("existing output: refused", rc == 1 and "File exists" in err, err)
    check("existing output: kept", open(os.path.join(d, "out"), "rb").read() == b"precious")

    # an existing sidecar is not replaced either, and the run leaves no output behind
    d = case_dir("existing sidecar")
    with open(os.path.join(d, "x"), "wb") as f:
        f.write(mb2)
    with open(os.path.join(d, "out.rsrc"), "wb") as f:
        f.write(b"precious")
    rc, said, err = run(os.path.join(d, "x"), os.path.join(d, "out"), ("--rsrc=sidecar",))
    check("existing sidecar: refused", rc == 1 and "File exists" in err, err)
    check("existing sidecar: kept, no output", open(os.path.join(d, "out.rsrc"), "rb").read() == b"precious" and
          not os.path.exists(os.path.join(d, "out")))
    rc, said, err = run(os.path.join(d, "x"), os.path.join(d, "o2"), ("--rsrc=bogus",))
    check("unknown --rsrc value", rc == 2 and "xattr, sidecar or auto" in err, err)


# --- binhex ---
ALPHABET = "!\"#$%&'()*+,-012345689@ABCDEFGHIJKLMNPQRSTUVXYZ[`abcdefhijklmpqr"


def rle(b):
    out = bytearray()
    i = 0
    while i < len(b):
        x = b[i]
        r = 1
        while i + r < len(b) and b[i + r] == x and r < 255:
            r += 1
        i += r
        if x == 0x90:  # a literal 0x90 is 0x90 0x00, and the rest of a run repeats it
            out += b"\x90\x00"
            if r > 1:
                out += bytes([0x90, r])
        elif r > 3:
            out += bytes([x, 0x90, r])
        else:
            out += bytes([x]) * r
    return bytes(out)


def hqx(packed, eol="\r"):
    """the BinHex text of run length coded bytes"""
    bits = "".join(format(b, "08b") for b in packed)
    bits += "0" * (-len(bits) % 6)
    text = "".join(ALPHABET[int(bits[i:i + 6], 2)] for i in range(0, len(bits), 6))
    lines = [text[i:i + 64] for i in range(0, len(text), 64)]
    return ("(This file must be converted with BinHex 4.0)" + eol * 2 + ":" + eol.join(lines) + ":" + eol).encode()


def binhex(name, type_, creator, flags, data, rsrc, bad=None, eol="\r", lead=b"", trailer=b"", version=0):
    """bad: "header", "data" or "rsrc" writes that CRC wrong; lead and trailer are run length coded bytes put around the file.
    The CRC is that of the bytes alone, as CPython's binhex module and every other BinHex tool write it."""
    n = name.encode()
    hdr = bytes([len(n)]) + n + bytes([version]) + type_ + creator + struct.pack(">HII", flags, len(data), len(rsrc))

    def c(b, which):
        return struct.pack(">H", crc(b) ^ (1 if bad == which else 0))

    return hqx(lead + rle(hdr + c(hdr, "header") + data + c(data, "data") + rsrc + c(rsrc, "rsrc")) + trailer, eol)


def binhex_independent_crc():
    """CRCs that do not come from our encoder: the check value of CRC-16/XMODEM, "123456789" is 0x31C3 and the CRC of
    nothing is 0, written as literals; and a header and forks as binascii.crc_hqx makes them for CPython's binhex."""
    check("crc check value", crc(b"123456789") == 0x31C3)
    hdr = b"\x01x\0APPLABCD" + struct.pack(">HII", 0, 9, 0)
    raw = hdr + struct.pack(">H", crc(hdr)) + b"123456789" + b"\x31\xc3" + b"\0\0"
    expect_unpack("binhex, check value CRC", {"x.hqx": hqx(rle(raw))}, "x.hqx", b"123456789", None, finder(TYPE, CREATOR)[:10] + bytes(22))
    data, rsrc = b"hello data", bytes(x for x in range(200) if x != 0x90)
    hdr = b"\x01x\0APPLABCD" + struct.pack(">HII", 0, len(data), len(rsrc))
    c = lambda b: struct.pack(">H", binascii.crc_hqx(b, 0))
    expect_unpack("binhex as CPython's binhex writes it", {"x.hqx": hqx(hdr + c(hdr) + data + c(data) + rsrc + c(rsrc))}, "x.hqx",
                  data, rsrc, finder(TYPE, CREATOR)[:10] + bytes(22))


def binhex_cases():
    # runs of a byte, a literal 0x90 and a run of them all go through the run length coding
    data = DATA + b"\0" * 300 + b"\x90" + b"\x90" * 7 + b"end"
    rsrc = RSRC_FORK + b"\xff" * 5
    # only the top five flag bits of a BinHex file are kept
    fi = finder(TYPE, CREATOR, flags=0x2000)[:10] + bytes(22)
    binhex_independent_crc()
    for eol in ("\r", "\n", "\r\n"):
        expect_unpack("binhex, line ends %r" % eol, {"x.hqx": binhex("x", TYPE, CREATOR, 0x2101, data, rsrc, eol=eol)}, "x.hqx",
                      data, rsrc, fi)
    expect_unpack("binhex without a resource fork", {"x.hqx": binhex("x", TYPE, CREATOR, 0x2101, data, b"")}, "x.hqx", data, None, fi)
    expect_unpack("binhex without a data fork", {"x.hqx": binhex("x", TYPE, CREATOR, 0x2101, b"", rsrc)}, "x.hqx", b"", rsrc, fi)

    good = binhex("x", TYPE, CREATOR, 0, data, rsrc)
    for which, what in (("header", "header"), ("data", "data fork"), ("rsrc", "resource fork")):
        expect_reject("binhex %s CRC" % which, {"x.hqx": binhex("x", TYPE, CREATOR, 0, data, rsrc, bad=which)}, "x.hqx",
                      "CRC error in the %s" % what)
    expect_reject("binhex without the closing colon", {"x.hqx": good.rstrip(b"\r\n:") + b"\r"}, "x.hqx", "truncated.*colon")
    expect_reject("binhex cut in the resource fork", {"x.hqx": good[:len(good) // 2] + b":\r"}, "x.hqx", "truncated")
    expect_reject("binhex invalid character", {"x.hqx": good.replace(b":", b":!7", 1)}, "x.hqx", "invalid character 0x37")
    expect_reject("binhex run marker at the end", {"x.hqx": binhex("x", TYPE, CREATOR, 0, data, rsrc, trailer=b"\x90")}, "x.hqx",
                  "ends in a run length marker")
    expect_reject("binhex run marker with nothing to repeat", {"x.hqx": binhex("x", TYPE, CREATOR, 0, data, rsrc, lead=b"\x90\x05")},
                  "x.hqx", "nothing to repeat")
    expect_reject("binhex name of 64 bytes", {"x.hqx": binhex("n" * 64, TYPE, CREATOR, 0, data, rsrc)}, "x.hqx", "name length")
    expect_reject("binhex name of 0 bytes", {"x.hqx": binhex("", TYPE, CREATOR, 0, data, rsrc)}, "x.hqx", "name length")
    expect_reject("binhex version 1", {"x.hqx": binhex("x", TYPE, CREATOR, 0, data, rsrc, version=1)}, "x.hqx", "unsupported version 1")
    expect_reject("binhex with an AppleDouble header beside it", {"x.hqx": good, "._x.hqx": stray_header()}, "x.hqx",
                  "BinHex file and .*\\._x\\.hqx is an AppleDouble header beside it")
    # a text that only mentions BinHex is not a container: with a header beside it, it is the data fork
    text = b"(This file must be converted with BinHex 4.0) is the first line of a BinHex file\n"
    expect_unpack("text that mentions BinHex, with an AppleDouble header", {"x.txt": text, "._x.txt": stray_header(finder(TYPE, CREATOR))},
                  "x.txt", text, None, finder(TYPE, CREATOR))
    expect_reject("binhex without data", {"x.hqx": b"(This file must be converted with BinHex 4.0)\r\r"}, "x.hqx", "colon")


# --- end binhex ---


# --- rez ---
REZ_SOURCE = """
data 'TEST' (128, "first") { $"0102 0304 0506 0708 090A" };
data 'TEST' (129) { $"FFEE" };
data 'DATA' (1000) { $"%s" };
""" % ("5A" * 1500)


def rez_cases(rez):
    d = case_dir("rez")
    src = os.path.join(d, "t.r")
    with open(src, "w") as f:
        f.write(REZ_SOURCE)
    with open(os.path.join(d, "d.dat"), "wb") as f:
        f.write(DATA)

    def build(out):
        p = subprocess.run([rez, "-t", "APPL", "-c", "ABCD", "--data", os.path.join(d, "d.dat"), "-o", os.path.join(d, out), src],
                           capture_output=True, text=True)
        check("rez -o " + out, p.returncode == 0, p.stderr)

    # what Rez itself says the forks are: its Basilisk layout is the data file plus raw fork files
    build("truth")
    rsrc = open(os.path.join(d, ".rsrc", "truth"), "rb").read()
    finf = open(os.path.join(d, ".finf", "truth"), "rb").read()
    check("rez: Finder info is type and creator", finf == finder(TYPE, CREATOR) and len(rsrc) > 1500)
    build("one.bin")
    expect_unpack("rez MacBinary", {"x": open(os.path.join(d, "one.bin"), "rb").read()}, "x", DATA, rsrc, finf)
    expect_unpack("rez MacBinary, sidecar", {"x": open(os.path.join(d, "one.bin"), "rb").read()}, "x", DATA, rsrc, finf,
                  ("--rsrc=sidecar",), "sidecar")
    build("one.as")
    expect_unpack("rez AppleSingle", {"x": open(os.path.join(d, "one.as"), "rb").read()}, "x", DATA, rsrc, finf)
    for header, name in (("._one", "one"), ("%one", "one")):
        build(header)
        files = {header: open(os.path.join(d, header), "rb").read(), name: open(os.path.join(d, name), "rb").read()}
        expect_unpack("rez AppleDouble " + header, files, header, DATA, rsrc, finf)
        expect_unpack("rez AppleDouble " + header + " next to the data fork", files, name, DATA, rsrc, finf)
        os.remove(os.path.join(d, header))
    mb = open(os.path.join(d, "one.bin"), "rb").read()
    expect_reject("rez MacBinary truncated in the resource fork", {"x": mb[:-100]}, "x", "truncated.*resource fork")
    expect_reject("rez MacBinary cut after the header", {"x": mb[:128]}, "x", "truncated")


# --- end rez ---


def xattrs_supported():
    probe = os.path.join(work, "probe")
    open(probe, "w").close()
    try:
        os.setxattr(probe, RSRC, b"x")
    except OSError as e:
        print("SKIP: the filesystem of %s has no user extended attributes (%s), so nothing can be unpacked here; "
              "the rejection checks, if any, ran" % (work, os.strerror(e.errno)), file=sys.stderr)
        return False
    finally:
        os.remove(probe)
    return True


def main():
    global macfork, work, shim_path
    macfork = os.path.abspath(sys.argv[1])
    suite = sys.argv[2]
    rez = sys.argv[3] if suite == "rez" else ""
    shim_path = os.path.abspath(sys.argv[3]) if suite == "containers" else ""
    if suite == "rez" and not os.access(rez, os.X_OK):
        print("SKIP: Rez was not built (%r); configure with -DMACFORK_BUILD_REZ=ON, which needs Boost.Wave and bison" % rez,
              file=sys.stderr)
        return 77
    work = tempfile.mkdtemp(prefix="macfork-test-", dir=os.getcwd())
    if suite == "containers":
        rejects()
    supported = xattrs_supported()
    if supported:
        if suite == "containers":
            unpacks()
            failing_xattrs()
            binhex_cases()
        else:
            rez_cases(os.path.abspath(rez))
    if failures:
        print("%d checks failed; the files are in %s" % (len(failures), work), file=sys.stderr)
        return 1
    shutil.rmtree(work)
    return 0 if supported else 77


sys.exit(main())

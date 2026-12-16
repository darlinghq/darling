#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Mutation test of the CFM-68K fixture's two host checks: the built resource fork passes, and every deliberate
corruption of it fails, for the reason the mutation is about.

usage: test_mutations.py OUTDIR      OUTDIR holds cfm68k.rsrc and roundtrip (the C round trip), as build.sh leaves them
Prints only failures; exit 1 if the unmodified file fails, or a mutation passes or fails for another reason.

Two groups. STRUCTURE mutations patch bytes of the resource fork and run check_structure.check on the result. ROUNDTRIP
mutations patch the extracted container (or hand the round trip the wrong file) and run the C program, whose checks of
the prepared words must fail. Each entry names what it breaks; the text must appear in the failure message.
"""
import os
import struct
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import check_structure as cs  # noqa: E402
import incparse  # noqa: E402
import rsrcfile  # noqa: E402

INC = incparse.load(os.path.join(HERE, "cfm68k.inc"))
A5 = INC["A5_OFF"]

outdir = sys.argv[1]
blob = open(os.path.join(outdir, "cfm68k.rsrc"), "rb").read()
res = rsrcfile.parse(blob)
base = {k: v[0] for k, v in res.items()}  # file offset of each resource's data
container = res[("rseg", 1)][1]
parsed = cs.parse_container(container)
secs = parsed["secs"]


def data_at(a5_offset):
    """Offset in the container of the byte at an A5 offset of the A5 world. The pattern data is one zero run of
    A5_OFF + 32 bytes, then one block copy of the rest; the counts are RT Figure 8-3 arguments of one or two bytes."""
    d = container[secs[1]["at"]:]
    zeros = A5 + INC["JT_OFF"]
    assert d[0] == 0 and d[1] == zeros, "pattern data layout changed"
    n = INC["DATA_SIZE"] - zeros
    count = bytes([0x80 | (n >> 7), n & 0x7F]) if n > 127 else bytes([n])
    assert d[2] == 0x20 and d[3:3 + len(count)] == count, "pattern data layout changed"
    return secs[1]["at"] + 3 + len(count) + (A5 + a5_offset - zeros)


def reloc_at(block):
    """Offset in the container of relocation block number `block`."""
    return secs[2]["at"] + parsed["reloc_bytes_end"] - 2 * len(parsed["relocs"]) + 2 * block


def in_rseg1(at, new):
    return (base[("rseg", 1)] + at, new)


def patch(key, at, new):
    return (base[key] + at, new)


V = INC["VEC_TRIPLE"]
MUTATIONS = [
    # (name, patches [(file offset, bytes)], text the failure must contain)
    ("vector triple: A5 and code words swapped",
     [in_rseg1(data_at(V), struct.pack(">II", A5, INC["SEGLOADER_OFF"]))], "vectors hold A5 offsets"),
    ("vector triple names segment 1",
     [in_rseg1(data_at(V + 8), struct.pack(">I", 1 * INC["SEGNO_UNIT"] + INC["SEG2_TRIPLE_W"]))], "belongs to CODE 2"),
    ("vector triple word offset past its segment",
     [in_rseg1(data_at(V + 8), struct.pack(">I", 2 * INC["SEGNO_UNIT"] + 0x400))], "outside CODE 2"),
    ("vector main third long has bit 31 set",
     [in_rseg1(data_at(INC["VEC_MAIN"] + 8), struct.pack(">I", 0x80000000 + INC["SEGNO_UNIT"] + INC["SEG1_MAIN_W"]))], "bit 31"),
    ("init vector with a third long",
     [in_rseg1(data_at(INC["VEC_INIT"] + 8), struct.pack(">I", 5))], "init vector is not a separate"),
    ("jump table flag entry has the wrong version",
     [in_rseg1(data_at(INC["JT_FLAG"] + 2), b"\xff\xfc")], "flag entry"),
    ("jump table entry 0 is not _LoadSeg",
     [in_rseg1(data_at(INC["JT_SEG1_BASE"] + 2), b"\xa9\xf4")], "regular jump table entries"),
    ("jump table entry 1 names segment 1",
     [in_rseg1(data_at(INC["JT_SEG2_VALUE"]), b"\x00\x01")], "entries in its header"),
    ("jump table entry 1 offset odd",
     [in_rseg1(data_at(INC["JT_SEG2_VALUE"] + 4), struct.pack(">I", INC["SEG2_VALUE"] + 1))], "even offset"),
    ("jump table classic entry loads segment 7",
     [in_rseg1(data_at(INC["JT_CLASSIC"] + 4), b"\x00\x07")], "classic-format entry"),
    ("pattern data zero run one byte short",
     [in_rseg1(secs[1]["at"] + 1, bytes([A5 + INC["JT_OFF"] - 1]))], "expands to"),
    ("CODE 2 header version",
     [patch(("CODE", 2), 0, b"\xff\xfe")], "header version"),
    ("CODE 2 header jump table count",
     [patch(("CODE", 2), 8, struct.pack(">I", 2))], "entries in its header"),
    ("CODE 1 header first vector",
     [patch(("CODE", 1), 12, struct.pack(">I", INC["VEC_CB"]))], "belongs to CODE 1 but names segment 2"),
    ("CODE 1 main loses the external entry glue",
     [patch(("CODE", 1), INC["SEG1_MAIN"], b"\x4e\x71")], "does not start with MOVE.L (A1),A5"),
    ("CODE 1 no longer calls segment 2 through the table",
     [patch(("CODE", 1), res[("CODE", 1)][1].index(struct.pack(">Hh", 0x4EAD, INC["JT_SEG2_VALUE"] + 2)) + 2, struct.pack(">h", INC["JT_SEG1_BASE"] + 2))],
     "no JSR through the jump table into segment 2"),
    ("model %_segLoader loses its A5 save",
     [in_rseg1(secs[0]["at"], b"\x4e\x71")], "does not start with MOVE.L A5,-(SP)"),
    ("model init routine loses the glue",
     [in_rseg1(secs[0]["at"] + INC["INSTALL_OFF"], b"\x4e\x71")], "init routine (model)"),
    ("CODE 0 start-up entry loads segment 5",
     [patch(("CODE", 0), 18, b"\x00\x05")], "start-up entry"),
    ("CODE 0 below-A5 size",
     [patch(("CODE", 0), 4, struct.pack(">I", 0x44))], "below-A5 size"),
    ("rseg 0 secondary resource ID names itself",
     [patch(("rseg", 0), 0x30, b"\x00\x00")], "secondary resource ID"),
    ("rseg 0 container ID is peff",
     [patch(("rseg", 0), 4, b"peff")], "rseg 0 header"),
    ("rseg 0 last valid CODE",
     [patch(("rseg", 0), 0x32, b"\x00\x03")], "last valid CODE"),
    ("rseg 0 memory address set",
     [patch(("rseg", 0), 0x24, b"\x00\x10\x00\x00")], "memory address"),
    ("cfrg architecture is pwpc",
     [patch(("cfrg", 0), 32, b"pwpc")], "cfrg architecture"),
    ("cfrg names rseg 3",
     [patch(("cfrg", 0), 32 + 31, b"\x03")], "cfrg length field is 3"),
    ("cfrg locator is the data fork",
     [patch(("cfrg", 0), 32 + 23, b"\x01")], "locator"),
    ("container architecture is pwpc",
     [in_rseg1(8, b"pwpc")], "architecture"),
    ("main is not in the vector table",
     [in_rseg1(secs[2]["at"] + 4, struct.pack(">I", A5 + INC["JT_SEG1_BASE"]))], "main is not a segment vector"),
    ("descriptor magic",
     [in_rseg1(data_at(INC["RD_OFF"]), b"\xaa\xfd")], "_MixedModeMagic"),
    ("descriptor procInfo is Pascal",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_PROCINFO"]), struct.pack(">I", 0xF0))], "procInfo"),
    ("descriptor points at main",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_PROCDESC"]), struct.pack(">I", A5 + INC["VEC_MAIN"]))], "a descriptor names main"),
    ("descriptor points outside the vectors",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_PROCDESC"]), struct.pack(">I", A5 + INC["JT_SEG2_VALUE"]))], "not a segment 1 transition vector"),
    ("descriptor points at a segment 2 vector",
     [in_rseg1(data_at(INC["RD_GN_OFF"] + INC["RD_PROCDESC"]), struct.pack(">I", A5 + INC["VEC_TRIPLE"]))], "not a segment 1 transition vector"),
    ("both descriptors name the same vector",
     [in_rseg1(data_at(INC["RD_GN_OFF"] + INC["RD_PROCDESC"]), struct.pack(">I", A5 + INC["VEC_CB"]))], "same vector"),
    ("selector function descriptor is C convention",
     [in_rseg1(data_at(INC["RD_GN_OFF"] + INC["RD_PROCINFO"]), struct.pack(">I", 0x3E1))], "procInfo"),
    ("selector function descriptor with a one-argument procInfo",
     [in_rseg1(data_at(INC["RD_GN_OFF"] + INC["RD_PROCINFO"]), struct.pack(">I", 0x0E0))], "procInfo"),
    ("descriptor flags 0 (a classic descriptor's)",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_FLAGS"]), b"\x00\x00")], "routineFlags"),
    ("descriptor flags: needs preparing",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_FLAGS"]), b"\x00\x06")], "routineFlags"),
    ("descriptor flags: relative",
     [in_rseg1(data_at(INC["RD_GN_OFF"] + INC["RD_FLAGS"]), b"\x00\x05")], "routineFlags"),
    ("descriptor ISA is PowerPC",
     [in_rseg1(data_at(INC["RD_OFF"] + INC["RD_ISA"]), b"\x01")], "ISA"),
    ("vector third long in the 20-bit layout",
     [in_rseg1(data_at(INC["VEC_MAIN"] + 8), struct.pack(">I", (1 << 20) + INC["SEG1_MAIN_W"]))], "names segment 0"),
    ("globals lie outside the A5 world",
     [patch(("rseg", 0), 0x34, struct.pack(">I", 64)), patch(("CODE", 0), 4, struct.pack(">I", 64))], "outside the 64 bytes below A5"),
    ("cfrg stack size",
     [patch(("cfrg", 0), 32 + 16, b"\x00\x01\x00\x00")], "appStackSize"),
    ("cfrg library directory",
     [patch(("cfrg", 0), 32 + 20, b"\x00\x00")], "appSubdirID"),
    ("cfrg current version",
     [patch(("cfrg", 0), 32 + 8, b"\x00\x00\x00\x01")], "version numbers"),
    ("code section shared by process",
     [in_rseg1(40 + 25, b"\x01")], "share kinds"),
    ("data section shared globally",
     [in_rseg1(40 + 28 + 25, b"\x04")], "share kinds"),
    ("relocation: vectors as 8-byte items",
     [in_rseg1(reloc_at(1), b"\x46\x04")], "relocated words differ"),
    ("relocation: the import dropped",
     [in_rseg1(reloc_at(2), b"\x80\x03")], "relocated words differ"),
    ("relocation: the first descriptor by code base",
     [in_rseg1(reloc_at(5), b"\x40\x00")], "relocated words differ"),
    ("relocation: the second descriptor dropped",
     [in_rseg1(reloc_at(7), b"\x80\x03")], "relocated words differ"),
    ("relocation: the imports swapped",
     [in_rseg1(reloc_at(2), b"\x60\x01\x60\x00")], "relocated words differ"),
    ("relocation: four vectors",
     [in_rseg1(reloc_at(1), b"\x44\x03")], "relocated words differ"),
    ("imported symbol renamed",
     [in_rseg1(container.index(b"CallUniversalProc"), b"X")], "imported symbols"),
    ("second imported symbol renamed",
     [in_rseg1(container.index(b"NewGestalt"), b"X")], "imported symbols"),
    ("imported library renamed",
     [in_rseg1(container.index(b"InterfaceLib"), b"X")], "imported libraries"),
    ("imported pointer starts nonzero",
     [in_rseg1(data_at(INC["G_IMPORT_CUP"]), b"\x00\x00\x00\x08")], "imported pointer"),
    ("relocation: an AppearanceLib import dropped",
     [in_rseg1(reloc_at(9), b"\x80\x03")], "relocated words differ"),
    ("relocation: the AppearanceLib imports swapped",
     [in_rseg1(reloc_at(9), b"\x60\x03\x60\x02")], "relocated words differ"),
    ("AppearanceLib symbol renamed",
     [in_rseg1(container.index(b"RegisterAppearanceClient"), b"X")], "imported symbols"),
    ("second AppearanceLib symbol renamed",
     [in_rseg1(container.index(b"SetThemeWindowBackground"), b"X")], "imported symbols"),
    ("relocation: the last AppearanceLib import dropped",
     [in_rseg1(reloc_at(13), b"\x80\x03")], "relocated words differ"),
    ("relocation: the fifth and sixth AppearanceLib imports swapped",
     [in_rseg1(reloc_at(11), b"\x60\x05\x60\x04")], "relocated words differ"),
    ("third AppearanceLib symbol renamed",
     [in_rseg1(container.index(b"GetThemeMenuBarHeight"), b"X")], "imported symbols"),
    ("fourth AppearanceLib symbol renamed",
     [in_rseg1(container.index(b"IsThemeInColor"), b"X")], "imported symbols"),
    ("fifth AppearanceLib symbol renamed",
     [in_rseg1(container.index(b"DrawThemeFocusRect"), b"X")], "imported symbols"),
    ("first NavigationLib symbol renamed",
     [in_rseg1(container.index(b"NavLibraryVersion"), b"X")], "imported symbols"),
    ("second NavigationLib symbol renamed",
     [in_rseg1(container.index(b"NavGetDefaultDialogOptions"), b"X")], "imported symbols"),
    ("third NavigationLib symbol renamed",
     [in_rseg1(container.index(b"NavDisposeReply"), b"X")], "imported symbols"),
    ("relocation: the last NavigationLib import dropped",
     [in_rseg1(reloc_at(16), b"\x80\x03")], "relocated words differ"),
    ("relocation: the first two NavigationLib imports swapped",
     [in_rseg1(reloc_at(14), b"\x60\x08\x60\x07")], "relocated words differ"),
    ("NavigationLib renamed",
     [in_rseg1(container.index(b"NavigationLib"), b"X")], "imported libraries"),
    ("AppearanceLib renamed",
     [in_rseg1(container.index(b"AppearanceLib"), b"X")], "imported libraries"),
    ("library count wrong",
     [in_rseg1(secs[2]["at"] + 24, struct.pack(">I", 1))], "loader counts"),
    ("the second library's first symbol index off by one",
     [in_rseg1(secs[2]["at"] + 56 + 24 + 16, struct.pack(">I", 1))], "imported libraries"),
    ("AppearanceLib pointer starts nonzero",
     [in_rseg1(data_at(INC["G_IMPORT_REG"]), b"\x00\x00\x00\x08")], "do not start as 0"),
    ("SIZE lacks is32BitCompatible",
     [patch(("SIZE", -1), 0, b"\x00\x00")], "is32BitCompatible"),
    ("data section total size has a tail",
     [in_rseg1(40 + 28 + 8, struct.pack(">I", INC["DATA_SIZE"] + 16))], "zero-filled tail"),
    ("pattern data truncated",
     [in_rseg1(40 + 28 + 16, struct.pack(">I", 20))], "off the section"),
]

failures = []


def expect(name, patches, text):
    mut = bytearray(blob)
    for at, new in patches:
        mut[at:at + len(new)] = new
    if bytes(mut) == blob:
        failures.append("%s: the patch changed nothing" % name)
        return
    try:
        cs.check(rsrcfile.parse(bytes(mut)))
    except (rsrcfile.Fail, struct.error, ValueError, IndexError) as e:
        if text not in str(e):
            failures.append("%s: failed for another reason: %s (wanted %r)" % (name, e, text))
        return
    failures.append("%s: passed the check" % name)


# the unmodified file passes
try:
    cs.check(res)
except Exception as e:  # noqa: BLE001
    failures.append("the unmodified fixture fails: %s" % e)
for m in MUTATIONS:
    expect(*m)


def roundtrip(container_bytes, rseg0_bytes):
    with tempfile.TemporaryDirectory(dir=outdir) as d:
        for name, b in (("container.bin", container_bytes), ("rseg0.bin", rseg0_bytes)):
            with open(os.path.join(d, name), "wb") as f:
                f.write(b)
        p = subprocess.run([os.path.join(outdir, "roundtrip"), os.path.join(d, "container.bin"), os.path.join(d, "rseg0.bin")],
                           capture_output=True, text=True)
    return p.returncode, p.stdout + p.stderr


rseg0 = res[("rseg", 0)][1]
rc, out = roundtrip(container, rseg0)
if rc != 0:
    failures.append("the unmodified container fails the round trip: %s" % out.strip())


def expect_rt(name, patches, text, rseg0_bytes=rseg0):
    mut = bytearray(container)
    for at, new in patches:
        mut[at:at + len(new)] = new
    if bytes(mut) == container and rseg0_bytes is rseg0:
        failures.append("%s: the patch changed nothing" % name)
        return
    rc, out = roundtrip(bytes(mut), rseg0_bytes)
    if rc == 0:
        failures.append("%s: passed the round trip" % name)
    elif text not in out:
        failures.append("%s: failed for another reason: %s (wanted %r)" % (name, out.strip(), text))


expect_rt("vector triple: A5 and code words swapped",
          [(data_at(V), struct.pack(">II", A5, INC["SEGLOADER_OFF"]))], "FAIL: vector triple")
expect_rt("init vector: first word is the %_segLoader's offset",
          [(data_at(INC["VEC_INIT"]), struct.pack(">I", INC["SEGLOADER_OFF"]))], "FAIL: vector init")
expect_rt("vectors relocated as 8-byte items", [(reloc_at(1), b"\x46\x04")], "FAIL: vector")
expect_rt("the import not relocated", [(reloc_at(2), b"\x80\x03")], "FAIL: imported pointer CallUniversalProc")
expect_rt("the second import not relocated", [(reloc_at(3), b"\x80\x03")], "FAIL: imported pointer NewGestalt")
expect_rt("the third import not relocated", [(reloc_at(9), b"\x80\x03")], "FAIL: imported pointer RegisterAppearanceClient")
expect_rt("the fourth import not relocated", [(reloc_at(10), b"\x80\x03")], "FAIL: imported pointer SetThemeWindowBackground")
expect_rt("the fifth import not relocated", [(reloc_at(11), b"\x80\x03")], "FAIL: imported pointer GetThemeMenuBarHeight")
expect_rt("the sixth import not relocated", [(reloc_at(12), b"\x80\x03")], "FAIL: imported pointer IsThemeInColor")
expect_rt("the seventh import not relocated", [(reloc_at(13), b"\x80\x03")], "FAIL: imported pointer DrawThemeFocusRect")
expect_rt("the eighth import not relocated", [(reloc_at(14), b"\x80\x03")], "FAIL: imported pointer NavLibraryVersion")
expect_rt("the ninth import not relocated", [(reloc_at(15), b"\x80\x03")], "FAIL: imported pointer NavGetDefaultDialogOptions")
expect_rt("the tenth import not relocated", [(reloc_at(16), b"\x80\x03")], "FAIL: imported pointer NavDisposeReply")
expect_rt("the descriptor relocated by the code base", [(reloc_at(5), b"\x40\x00")], "FAIL: descriptor procDescriptor")
expect_rt("the second descriptor relocated by the code base", [(reloc_at(7), b"\x40\x00")], "FAIL: selector function descriptor")
expect_rt("the descriptor's position skip is 8 bytes short", [(reloc_at(4), b"\x80\x0b")], "FAIL: descriptor procDescriptor")
expect_rt("the imported library renamed", [(container.index(b"InterfaceLib"), b"X")], "FAIL: prepare")
expect_rt("the second imported library renamed", [(container.index(b"AppearanceLib"), b"X")], "FAIL: prepare")
expect_rt("the third imported library renamed", [(container.index(b"NavigationLib"), b"X")], "FAIL: prepare")
expect_rt("the container handed over is rseg 0's twin", [], "FAIL: rseg 0 is not a container", rseg0_bytes=container)

if failures:
    for f in failures:
        print("FAIL: " + f)
    sys.exit(1)

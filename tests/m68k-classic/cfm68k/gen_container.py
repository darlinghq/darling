#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Writes the byte-built resources of the CFM-68K application fixture, from "Mac OS Runtime Architectures" (RT) only.

usage: gen_container.py OUTDIR      reads OUTDIR/segloader.bin, writes cfrg.bin, rseg0.bin and rseg1.bin there, and
                                    rseg1_noimports.bin: rseg 1 without its imports (check_noimports.py), for the engine tests
                                    whose resolver refuses CallUniversalProc until Mixed Mode is wired

  cfrg 0   the code fragment resource, RT Listing 1-2, 1-3 and 1-8: one m68k application member, resource locator,
           'rseg' ID 0
  rseg 0   the descriptor, RT Figure 9-5 (0x38 bytes): a copy of rseg 1's container header fields with 'rseg' where a
           PEF header has 'peff', the secondary resource ID (1) and the rest
  rseg 1   a PEF container, RT chapter 8: section 0 code (the model %_segLoader, segloader.s), section 1 pattern
           initialized data (the A5 world: jump table, application vectors, imported pointer, routine descriptor),
           section 2 loader (two imported libraries, two and five symbols, the relocations of section 1, no exports)

The numbers come from cfm68k.inc through common/incparse.py. Where RT is silent, the choice is a GUESS row in README.md.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import incparse  # noqa: E402

INC = incparse.load(os.path.join(HERE, "cfm68k.inc"))
globals().update(INC)
assert GLOBALS_LOWEST >= max(-v for k, v in INC.items() if k.startswith("G_") and v < 0), "a global lies below the A5 world"
assert BELOW_A5 >= GLOBALS_LOWEST, "the A5 world is smaller than its globals"

# RT Listing 8-6 relocation opcodes, already shifted into the high 7 bits of a 16-bit block.
RELOC_BY_SECT_D = 0x21 << 9
RELOC_TVECTOR12 = 0x22 << 9
RELOC_SM_BY_IMPORT = 0x30 << 9
RELOC_INCR_POSITION = 0x8 << 12

# The imported libraries in order, each with its symbols; import indexes 0 to 9: G_IMPORT_CUP, G_IMPORT_NG, G_IMPORT_REG, G_IMPORT_STWB, G_IMPORT_MBH,
# G_IMPORT_ITIC, G_IMPORT_FRECT (one routine of each frame shape of Appearance 1.0.1: an out pointer, a Boolean result, a rectangle and a Boolean),
# G_IMPORT_NVER, G_IMPORT_NOPT, G_IMPORT_NDISP (three of Navigation Services 1.0, C frames: no argument, one pointer in, one pointer)
IMPORT_LIBRARIES = ((b"InterfaceLib", (b"CallUniversalProc", b"NewGestalt")),
                    (b"AppearanceLib", (b"RegisterAppearanceClient", b"SetThemeWindowBackground", b"GetThemeMenuBarHeight", b"IsThemeInColor",
                                        b"DrawThemeFocusRect")),
                    (b"NavigationLib", (b"NavLibraryVersion", b"NavGetDefaultDialogOptions", b"NavDisposeReply")))
SYMBOL_CLASS_TVECT = 2  # RT Table 8-3: transition vector

PEF_CODE, PEF_PATTERN_DATA, PEF_LOADER = 0, 2, 4  # RT Table 8-1
SHARE_PROCESS, SHARE_GLOBAL = 1, 4  # RT Table 8-2


def pidata_arg(n):
    """RT Figure 8-3: seven bits per byte, most significant first, high bit set on all but the last."""
    groups = [n & 0x7F]
    n >>= 7
    while n:
        groups.append(0x80 | (n & 0x7F))
        n >>= 7
    return bytes(reversed(groups))


def pidata(image):
    """The data section as pattern-initialization instructions (RT 8-10 to 8-13): the leading zeros (the globals below A5
    and the 32 bytes above it), then a block copy of everything else."""
    zeros = BELOW_A5 + JT_OFF
    assert image[:zeros] == bytes(zeros)
    rest = bytes(image[zeros:])
    return b"\x00" + pidata_arg(zeros) + b"\x20" + pidata_arg(len(rest)) + rest


def a5_world():
    """The data section as it is before relocation (RT 9-6, 9-7: vectors hold offsets), DATA_SIZE bytes."""
    img = bytearray(DATA_SIZE)

    def put(a5_offset, data):
        at = A5_OFF + a5_offset
        img[at:at + len(data)] = data

    # RT Figure 9-2: the classic-format entry, the flag entry (CG5), the reserved entry, then regular entries (CF5).
    put(JT_CLASSIC, struct.pack(">HHHH", 0x0004, 0x3F3C, 6, _LoadSeg))  # $0004, MOVE.W #6,-(SP), _LoadSeg
    put(JT_FLAG, struct.pack(">HHI", 0, SEG_VERSION, 0))
    put(JT_SEG1_BASE, struct.pack(">HHI", 1, _LoadSeg, SEG1_BASE))
    put(JT_SEG2_VALUE, struct.pack(">HHI", 2, _LoadSeg, SEG2_VALUE))

    # RT Figure 9-3, unprepared: the %_segLoader offset in the code section, the A5 offset in the data section, and the
    # segment number and word offset (CF4). The init vector names a routine of the code section, no segment.
    put(VEC_MAIN, struct.pack(">III", SEGLOADER_OFF, A5_OFF, 1 * SEGNO_UNIT + SEG1_MAIN_W))
    put(VEC_CB, struct.pack(">III", SEGLOADER_OFF, A5_OFF, 1 * SEGNO_UNIT + SEG1_CB_W))
    put(VEC_GN, struct.pack(">III", SEGLOADER_OFF, A5_OFF, 1 * SEGNO_UNIT + SEG1_GN_W))
    put(VEC_TRIPLE, struct.pack(">III", SEGLOADER_OFF, A5_OFF, 2 * SEGNO_UNIT + SEG2_TRIPLE_W))
    put(VEC_INIT, struct.pack(">III", INSTALL_OFF, A5_OFF, 0))

    # The static routine descriptors (MMM Listing 2-5 and the RoutineDescriptor and RoutineRecord structures):
    # procDescriptor holds the offset, in the data section, of the routine's transition vector, which RelocBySectD turns
    # into an address. ISA kM68kISA with Listing 2-5's flags (CF9).
    def rd(procinfo, vec):
        d = struct.pack(">HBBIBBH", RD_MAGIC, RD_VERSION, 0, 0, 0, 0, 0)  # trap, version, flags, reserved, reserved, info, count-1
        d += struct.pack(">IBBHIII", procinfo, 0, 0, RD_ROUTINE_FLAGS, A5_OFF + vec, 0, 0)
        assert len(d) == RD_SIZE
        return d

    put(RD_OFF, rd(CB_PROCINFO, VEC_CB))
    put(RD_GN_OFF, rd(GN_PROCINFO, VEC_GN))
    return bytes(img)


def relocations(imports=True):
    """The relocation blocks of the data section (RT Listing 8-6; relocAddress starts at 0, sectionC and sectionD at
    sections 0 and 1). The code section needs none: it is position independent. Without imports the RelocSmByImport blocks
    are one RelocIncrPosition over the first eight bytes (the import slots stay zero) and the last eight, with the skip to them, are left out."""
    first = A5_OFF + VEC_MAIN
    blocks = [
        RELOC_INCR_POSITION | (first - 1),              # to the vector table
        RELOC_TVECTOR12 | (5 - 1),                      # five 12-byte vectors: + code base, + data base, third untouched (CG22)
        *([RELOC_SM_BY_IMPORT | 0,                      # the imported pointers after them: + import 0
           RELOC_SM_BY_IMPORT | 1]                      # + import 1
          if imports else [RELOC_INCR_POSITION | (8 - 1)]),
        RELOC_INCR_POSITION | (RD_PROCDESC - 1),        # over the first descriptor to its procDescriptor
        RELOC_BY_SECT_D | (1 - 1),                      # procDescriptor += data base
        RELOC_INCR_POSITION | (RD_SIZE - 4 - 1),        # over the rest of it and the next one's start
        RELOC_BY_SECT_D | (1 - 1),
        *([RELOC_INCR_POSITION | (8 - 1),               # over the second descriptor's last eight bytes to the AppearanceLib pointers
           RELOC_SM_BY_IMPORT | 2,                      # + import 2
           RELOC_SM_BY_IMPORT | 3,                      # + import 3
           RELOC_SM_BY_IMPORT | 4,                      # the three after them: imports 4 to 6
           RELOC_SM_BY_IMPORT | 5,
           RELOC_SM_BY_IMPORT | 6,
           RELOC_SM_BY_IMPORT | 7,                      # NavigationLib's three: imports 7 to 9
           RELOC_SM_BY_IMPORT | 8,
           RELOC_SM_BY_IMPORT | 9] if imports else []),
    ]
    assert first + 5 * VEC_SIZE == A5_OFF + G_IMPORT_CUP and G_IMPORT_NG + 4 == RD_OFF and RD_OFF + RD_SIZE == RD_GN_OFF
    assert RD_GN_OFF + RD_SIZE == G_IMPORT_REG and G_IMPORT_REG + 4 == G_IMPORT_STWB
    assert G_IMPORT_STWB + 4 == G_IMPORT_MBH and G_IMPORT_MBH + 4 == G_IMPORT_ITIC and G_IMPORT_ITIC + 4 == G_IMPORT_FRECT
    assert G_IMPORT_FRECT + 4 == G_IMPORT_NVER and G_IMPORT_NVER + 4 == G_IMPORT_NOPT and G_IMPORT_NOPT + 4 == G_IMPORT_NDISP
    return b"".join(struct.pack(">H", b) for b in blocks), len(blocks)


def loader_section(reloc_bytes, reloc_count, imports=True):
    """RT Listing 8-3 to 8-5 and Figures 8-6 to 8-8: header, three libraries, ten symbols, one relocation header for
    section 1, the relocation blocks, the strings, and a one-slot export hash table with no exports."""
    libraries = IMPORT_LIBRARIES if imports else ()
    nsyms = sum(len(syms) for _, syms in libraries)
    reloc_pad = (-len(reloc_bytes)) % 4
    lib_at = 56
    sym_at = lib_at + 24 * len(libraries)
    rh_at = sym_at + 4 * nsyms
    reloc_at = rh_at + 12
    # the strings: each library's name, then the names of its symbols; offsets are from the start of the string table
    strings = b""
    lib = b""
    sym = b""
    first = 0
    for name, syms in libraries:
        lib += struct.pack(">IIIIIBBH", len(strings), 0, 0, len(syms), first, 0, 0, 0)  # name, versions 0, its symbols from first, options 0
        strings += name + b"\0"
        for n in syms:
            sym += struct.pack(">I", (SYMBOL_CLASS_TVECT << 24) | len(strings))
            strings += n + b"\0"
        first += len(syms)
    strings_at = reloc_at + len(reloc_bytes) + reloc_pad
    hash_at = strings_at + len(strings) + (-len(strings)) % 4
    hdr = struct.pack(">iIiIiIIIIIIIII",
                      1, A5_OFF + VEC_MAIN,   # main: a vector in section 1 (CG20)
                      1, A5_OFF + VEC_INIT,   # init: the install vector
                      -1, 0,                  # no term
                      len(libraries), nsyms,  # three libraries, ten imported symbols (none in the variant)
                      1, reloc_at,            # one relocation header, relocation instructions offset
                      strings_at, hash_at,
                      0,                      # hash table power: 1 slot
                      0)                      # no exports
    rh = struct.pack(">HHII", 1, 0, reloc_count, 0)
    sec = hdr + lib + sym + rh + reloc_bytes + bytes(reloc_pad) + strings
    sec += bytes(hash_at - len(sec)) + struct.pack(">I", 0)
    return sec


def container(code, imports=True):
    """RT Listing 8-1 and 8-2: a 40-byte header, three 28-byte section headers, then the contents."""
    image = a5_world()
    data = pidata(image)
    relocs, nrelocs = relocations(imports)
    loader = loader_section(relocs, nrelocs, imports)
    code_at = 128
    data_at = code_at + len(code) + (-len(code)) % 4
    loader_at = data_at + len(data) + (-len(data)) % 4

    def section(kind, share, total, unpacked, packed, at):
        return struct.pack(">iIIIIIBBBB", -1, 0, total, unpacked, packed, at, kind, share, 0, 0)

    hdr = b"Joy!peffm68k" + struct.pack(">IIIIIHHI", 1, 0, 0, 0, 0, 3, 2, 0)  # version 1, stamp, three versions, counts, reserved
    sections = (section(PEF_CODE, SHARE_GLOBAL, len(code), len(code), len(code), code_at)
                + section(PEF_PATTERN_DATA, SHARE_PROCESS, DATA_SIZE, DATA_SIZE, len(data), data_at)
                + section(PEF_LOADER, SHARE_GLOBAL, 0, 0, len(loader), loader_at))
    blob = hdr + sections
    assert len(blob) == 124
    blob += bytes(code_at - len(blob)) + code + bytes(data_at - code_at - len(code))
    blob += data + bytes(loader_at - data_at - len(data)) + loader
    return blob


def rseg0(rseg1):
    """RT Figure 9-5: the container header's first 0x24 bytes with 'rseg' as the container ID, then the memory address
    (0 before preparation, CG7), the number of exports, a reserved long, the secondary resource ID, the last CODE
    resource and the below-A5 size."""
    d = bytearray(rseg1[:0x24])
    d[4:8] = b"rseg"
    return bytes(d) + struct.pack(">IIIHHI", 0, 0, 0, 1, 2, BELOW_A5)


def cfrg():
    """RT Listing 1-2, 1-3 and 1-8: one entry, as the CFM-68K application of Listing 1-8 has it. The constants RT names
    but does not give are CF10, the member layout CF11 in README.md."""
    name = b"cfm68k-app"
    fixed = (b"m68k"                          # architecture kMotorola68KCFragArch
             + struct.pack(">HBB", 0, 0, 0)   # reservedA, reservedB, updateLevel kIsCompleteCFrag
             + struct.pack(">III", 0, 0, 0)   # current and oldest definition version kNoVersionNum, stack size default
             + struct.pack(">h", -1)          # library directory kNoAppSubFolder
             + struct.pack(">BB", 1, 2)       # usage kApplicationCFrag, where kResourceCFragLocator
             + b"rseg" + struct.pack(">I", 0)  # offset = the resource type kRSEG, length = the ID kSegIDZero
             + struct.pack(">II", 0, 0)       # reservedC, reservedD
             + struct.pack(">H", 0))          # extensionCount
    name_field = bytes([len(name)]) + name
    size = len(fixed) + 2 + len(name_field)   # + the memberSize field
    size += (-size) % 4
    member = fixed + struct.pack(">H", size) + name_field
    member += bytes(size - len(member))
    head = struct.pack(">IIHHIIIIHH", 0, 0, 0, 1, 0, 0, 0, 0, 0, 1)  # reserved, version 1, reserved, one member
    return head + member


def main(argv):
    if len(argv) != 2:
        sys.exit(__doc__)
    out = argv[1]
    code = open(os.path.join(out, "segloader.bin"), "rb").read()
    assert len(code) > INSTALL_OFF, "segloader.bin is shorter than its install routine's offset"
    r1 = container(code)
    for name, blob in (("cfrg.bin", cfrg()), ("rseg0.bin", rseg0(r1)), ("rseg1.bin", r1),
                       ("rseg1_noimports.bin", container(code, imports=False))):
        with open(os.path.join(out, name), "wb") as f:
            f.write(blob)


if __name__ == "__main__":
    main(sys.argv)

#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Host-side structural check of the CFM-68K application fixture's resource fork (no emulator, no libpef involved).

usage: check_structure.py FIXTURE.rsrc [--extract DIR]
       check the file, print "structure ok" or fail with a message; with --extract, then write DIR/rseg0.bin and
       DIR/container.bin (the resource rseg 0 names, rseg 1), the inputs of the libpef round trip

Everything is parsed here from "Mac OS Runtime Architectures" (RT), independently of libpef, of Rez and of the
generator: the resource fork (common/rsrcfile.py), the code fragment resource (RT 1-25 to 1-33, Listing 1-2, 1-3,
1-8), the 'rseg' 0 descriptor (Figure 9-5), the PEF container (chapter 8: header, section headers, pattern
initialization, loader section, relocations), the jump table (Figure 9-2), the segment headers (Figure 9-1), the
application transition vectors (Figure 9-3), CODE 0 (Figure 9-4) and the routine descriptor (Mixed Mode Manager).

What it proves: the resources are exactly cfrg 0, rseg 0, rseg 1, CODE 0 to 2 and SIZE -1; cfrg 0 names an m68k
application in resource rseg 0, whose secondary ID names the container; the container has a code section, a pattern
data section and a loader section, ten imports by name (two from InterfaceLib, five from AppearanceLib, three from NavigationLib), and relocations
that reach exactly the vector words, the imported pointers and the descriptors; the jump table has its three leading entries and regular
entries naming real routines of real segments; each segment's header counts and offsets match the table and the
vectors; every vector holds the model %_segLoader's offset (or the init routine's), the A5 offset and the right
segment and word offset; the descriptor starts with _MixedModeMagic and points at the callback's vector. The numbers
are then compared with cfm68k.inc, which the 68k sources and the generator were built from. The 68k code of the
model %_segLoader and of the segments is OUR OWN code, so a few of its words (the glue every external entry starts
with, the jump table calls) are checked; nothing here reads any real application's code. It runs no 68k code.
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "common"))
import incparse  # noqa: E402
import rsrcfile  # noqa: E402
from pefread import be, cstr, parse_pidata, run_relocs  # noqa: E402
from rsrcfile import Fail, need  # noqa: E402

LOAD_SEG = 0xA9F0
MOVE_W_IMM_PREDEC_SP = 0x3F3C
JSR_D16_A5 = 0x4EAD
MOVE_L_A5_PREDEC_SP = 0x2F0D
MOVEA_L_A1_IND_A5 = 0x2A51  # MOVE.L (A1),A5: the glue every external entry starts with (RT 2-13)
EXPECTED = {("cfrg", 0), ("rseg", 0), ("rseg", 1), ("CODE", 0), ("CODE", 1), ("CODE", 2), ("SIZE", -1)}
SIZE_32BIT_COMPATIBLE = 0x0080


def parse_cfrg(blob, resources):
    """RT Listing 1-2 (a 32-byte header) and 1-3 (the member). Returns (member fields, name)."""
    need(len(blob) >= 32 + 44, "cfrg is %d bytes, shorter than its header and one member" % len(blob))
    ra, rb, rc, version, rd, re_, rf, rg, rh, count = be("IIHHIIIIHH", blob, 0)
    need((ra, rb, rc, rd, re_, rf, rg, rh) == (0,) * 8, "cfrg reserved fields are not zero")
    need(version == 1, "cfrg version %d, expected 1" % version)
    need(count == 1, "cfrg has %d members, the fixture has one" % count)
    m = 32
    arch = blob[m:m + 4]
    res_a, res_b, update = be("HBB", blob, m + 4)
    cur, old, stack = be("III", blob, m + 8)
    libdir, usage, where = be("hBB", blob, m + 20)
    offset, length, res_c, res_d = be("4sIII", blob, m + 24)
    ext_count, member_size = be("HH", blob, m + 40)
    nlen = blob[m + 44]
    name = blob[m + 45:m + 45 + nlen]
    need(arch == b"m68k", "cfrg architecture %r, expected 'm68k' (kMotorola68KCFragArch)" % arch)
    need((res_a, res_b, res_c, res_d) == (0, 0, 0, 0), "cfrg member reserved fields are not zero")
    need(update == 0, "cfrg updateLevel %d, expected kIsCompleteCFrag (0, a base fragment)" % update)
    need((cur, old) == (0, 0), "cfrg version numbers %r, expected kNoVersionNum (0) twice (RT 1-31)" % ((cur, old),))
    need(stack == 0, "cfrg appStackSize %d, expected kDefaultStackSize (0, CF10)" % stack)
    need(libdir == -1, "cfrg appSubdirID %d, expected kNoAppSubFolder (-1, CF10)" % libdir)
    need(usage == 1, "cfrg usage %d, expected kApplicationCFrag (1)" % usage)
    need(where == 2, "cfrg locator %d, expected kResourceCFragLocator (2, kOnDiskSegmented)" % where)
    need(offset == b"rseg", "cfrg offset field is %r, expected the resource type 'rseg' (RT 1-28)" % offset)
    need(length == 0, "cfrg length field is %d, expected the resource ID 0 (kSegIDZero)" % length)
    need(ext_count == 0, "cfrg extension count %d, expected 0" % ext_count)
    need(member_size == len(blob) - m, "cfrg member size %d, the member is %d bytes" % (member_size, len(blob) - m))
    need(member_size % 4 == 0 and member_size >= 45 + nlen, "cfrg member size %d is not 4-aligned or too short" % member_size)
    need(blob[m + 45 + nlen:] == bytes(member_size - 45 - nlen), "cfrg padding after the name is not zero")
    need(("rseg", length) in resources, "cfrg names rseg %d, which does not exist" % length)
    return length, name


def parse_container(blob):
    """RT chapter 8. Returns a dict with the pieces the rest of the check needs."""
    need(len(blob) >= 40, "container shorter than its 40-byte header")
    tag1, tag2, arch = blob[0:4], blob[4:8], blob[8:12]
    need(tag1 == b"Joy!" and tag2 == b"peff", "container tags %r %r, expected 'Joy!' 'peff'" % (tag1, tag2))
    need(arch == b"m68k", "container architecture %r, expected 'm68k'" % arch)
    version, stamp, old_def, old_imp, current, nsec, ninst, res = be("IIIIIHHI", blob, 12)
    need(version == 1, "container format version %d" % version)
    need(res == 0, "container reservedA is not zero")
    need(nsec == 3 and ninst == 2, "container has %d sections, %d loadable; expected 3 and 2" % (nsec, ninst))
    secs = []
    for i in range(nsec):
        name, default, total, unpacked, packed, at, kind, share, align, resv = be("iIIIIIBBBB", blob, 40 + 28 * i)
        need(at + packed <= len(blob), "section %d runs past the container" % i)
        secs.append(dict(name=name, default=default, total=total, unpacked=unpacked, packed=packed, at=at,
                         kind=kind, share=share, data=blob[at:at + packed]))
    need([s["kind"] for s in secs] == [0, 2, 4], "section kinds %r, expected code, pattern data, loader" % [s["kind"] for s in secs])
    need(all(s["name"] == -1 for s in secs), "a section has a name")
    need(secs[0]["total"] == secs[0]["unpacked"] == secs[0]["packed"], "code section sizes differ")
    need(secs[1]["total"] == secs[1]["unpacked"], "data section has a zero-filled tail the fixture does not use")
    need([s["share"] for s in secs] == [4, 1, 4], "section share kinds %r, expected global, process, global (CF16)" % [s["share"] for s in secs])
    spans = sorted((s["at"], s["at"] + s["packed"]) for s in secs)
    need(spans[0][0] >= 40 + 28 * nsec and all(a[1] <= b[0] for a, b in zip(spans, spans[1:])), "sections overlap or overlap the headers")
    need(secs[2]["at"] + secs[2]["packed"] == len(blob), "container has bytes after the loader section")
    image = parse_pidata(secs[1]["data"], secs[1]["unpacked"])

    ld = secs[2]["data"]
    (main_s, main_o, init_s, init_o, term_s, term_o, nlib, nsym, nrh, reloc_at, str_at, hash_at, hash_pow,
     nexp) = be("iIiIiIIIIIIIII", ld, 0)
    need(term_s == -1, "the loader has a term routine")
    need((nlib, nsym, nrh, nexp) == (3, 10, 1, 0), "loader counts %r, expected 3 libraries, 10 symbols, 1 reloc header, 0 exports" % ((nlib, nsym, nrh, nexp),))
    lib_at = 56
    libs = []
    for i in range(nlib):
        l_name, l_old, l_cur, l_nsym, l_first, l_opt = be("IIIIIB", ld, lib_at + 24 * i)
        libs.append((cstr(ld, str_at + l_name), l_nsym, l_first, l_opt))
    sym_at = lib_at + 24 * nlib
    syms = [be("I", ld, sym_at + 4 * i)[0] for i in range(nsym)]
    rh_at = sym_at + 4 * nsym
    r_sec, r_resa, r_count, r_first = be("HHII", ld, rh_at)
    need(r_sec == 1 and r_resa == 0 and r_first == 0, "relocation header %r is not section 1 from offset 0" % ((r_sec, r_resa, r_first),))
    need(reloc_at == rh_at + 12, "relocation instructions are not right after the relocation header")
    relocs = [be("H", ld, reloc_at + 2 * i)[0] for i in range(r_count)]
    return dict(secs=secs, image=image, code=secs[0]["data"], loader=ld,
                main=(main_s, main_o), init=(init_s, init_o),
                libraries=libs, symbols=[(cstr(ld, str_at + (x & 0xFFFFFF)), x >> 24) for x in syms],
                relocs=relocs, reloc_bytes_end=reloc_at + 2 * r_count,
                str_at=str_at, hash_at=hash_at, hash_pow=hash_pow, header=blob[:0x24])


def check(res):
    need(set(res) == EXPECTED, "resources are %r, expected exactly %r" % (sorted(res), sorted(EXPECTED)))
    inc = incparse.load(os.path.join(HERE, "cfm68k.inc"))

    # cfrg 0 -> rseg 0 -> its secondary resource -> the container
    seg_id, _name = parse_cfrg(res[("cfrg", 0)][1], res)
    r0 = res[("rseg", seg_id)][1]
    need(len(r0) == 0x38, "rseg %d is %d bytes, RT Figure 9-5 has 0x38" % (seg_id, len(r0)))
    tag1, tag2, arch, version = r0[0:4], r0[4:8], r0[8:12], be("I", r0, 12)[0]
    need((tag1, tag2, arch, version) == (b"Joy!", b"rseg", b"m68k", 1), "rseg 0 header %r" % ((tag1, tag2, arch, version),))
    nsec0, ninst0, memory, nexp0, resv, second, last_code, below = be("HHIIIHHI", r0, 0x20)
    need(resv == 0 and memory == 0, "rseg 0 memory address or reserved field is not zero before preparation")
    need(("rseg", second) in res and second != seg_id, "rseg 0's secondary resource ID %d names no other rseg resource" % second)
    c = parse_container(res[("rseg", second)][1])
    need(r0[0x00:0x04] == c["header"][0:4] and r0[0x08:0x20] == c["header"][8:0x20],
         "rseg 0 does not copy the container header's fields (RT 9-9)")
    need((nsec0, ninst0) == (3, 2), "rseg 0 section counts %d, %d differ from the container's" % (nsec0, ninst0))
    need(nexp0 == 0, "rseg 0 export count %d, the container has none" % nexp0)
    codes = sorted(n for (t, n) in res if t == "CODE")
    need(last_code == codes[-1], "rseg 0 last valid CODE is %d, the highest CODE is %d" % (last_code, codes[-1]))

    # CODE 0 (Figure 9-4)
    code0 = res[("CODE", 0)][1]
    need(len(code0) == 0x18, "CODE 0 is %d bytes, RT Figure 9-4 has 0x18" % len(code0))
    above, below0, jt_size, jt_off = be("IIII", code0, 0)
    need(be("HHHH", code0, 16) == (0x0004, MOVE_W_IMM_PREDEC_SP, 6, LOAD_SEG),
         "CODE 0's start-up entry is not $0004, MOVE.W #6,-(SP), _LoadSeg")
    need((jt_size, jt_off) == (8, 32), "CODE 0 jump table size/offset %d/%d, expected 8/32" % (jt_size, jt_off))
    need(below0 == below, "CODE 0 below-A5 size %d differs from rseg 0's %d" % (below0, below))
    lowest = max(-v for k, v in inc.items() if k.startswith("G_") and v < 0)
    need(below >= lowest, "a global lies at -%d(A5), outside the %d bytes below A5 (CODE 0 and rseg 0 agree on)" % (lowest, below))

    # the A5 world
    img = c["image"]
    a5 = below
    need(above == len(img) - a5, "CODE 0 above-A5 size %d, the A5 world has %d bytes above A5" % (above, len(img) - a5))
    need(img[:a5 + 32] == bytes(a5 + 32), "the globals below A5 or the 32 bytes above it are not zero (RT Figure 9-2)")
    jt = a5 + 32
    need(be("HHHH", img, jt) == (0x0004, MOVE_W_IMM_PREDEC_SP, 6, LOAD_SEG), "jump table classic-format entry is wrong")
    need(be("HHI", img, jt + 8) == (0, 0xFFFD, 0), "jump table flag entry is not 0, $FFFD, 0 (CG5)")
    need(img[jt + 16:jt + 24] == bytes(8), "jump table reserved entry is not zero")
    entries = []
    at = jt + 24
    while be("H", img, at)[0] != 0 and be("H", img, at + 2)[0] == LOAD_SEG:
        entries.append(be("HHI", img, at)[0::2])  # (segment, byte offset)
        at += 8
    need(entries, "no regular jump table entries")
    vec0 = at
    need(len(entries) == 2, "%d regular entries, the fixture has 2" % len(entries))
    for n, (seg, off) in enumerate(entries):
        need(("CODE", seg) in res and seg != 0, "entry %d names segment %d, which is not a CODE resource" % (n, seg))
        need(off % 2 == 0 and 0x28 <= off < len(res[("CODE", seg)][1]), "entry %d: offset %d is not an even offset inside CODE %d after its header" % (n, off, seg))

    # segment headers and the vectors
    vectors = {}  # A5 offset -> (first, second, third)
    seg_vectors = {}
    for seg in (1, 2):
        code = res[("CODE", seg)][1]
        need(len(code) > 0x28, "CODE %d has no code after its header" % seg)
        ver, resv0, jfirst, jcount, vfirst, vcount = be("HHIIII", code, 0)
        need((ver, resv0) == (0xFFFD, 0) and code[0x14:0x28] == bytes(20), "CODE %d header version or reserved words are wrong" % seg)
        mine = [i for i, (s, _) in enumerate(entries) if s == seg]
        need(jcount == len(mine) and mine == list(range(mine[0], mine[0] + len(mine))),
             "CODE %d: %d entries in its header, the table has %r" % (seg, jcount, mine))
        need(jfirst == 32 + 24 + 8 * mine[0], "CODE %d header says first entry at A5+%d, the table has it at A5+%d" % (seg, jfirst, 32 + 24 + 8 * mine[0]))
        need(vfirst >= vec0 - a5 and (vfirst - (vec0 - a5)) % 12 == 0, "CODE %d first vector A5+%d is not in the vector table" % (seg, vfirst))
        seg_vectors[seg] = (vfirst, vcount)
        for k in range(vcount):
            v = be("III", img, a5 + vfirst + 12 * k)
            vectors[vfirst + 12 * k] = v
            vseg, voff = (v[2] >> 21) & 0x3FF, (v[2] & 0x1FFFFF) * 2  # CF4
            need(v[2] >> 31 == 0, "vector at A5+%d: bit 31 of its third long is set" % (vfirst + 12 * k))
            need(vseg == seg, "vector at A5+%d belongs to CODE %d but names segment %d" % (vfirst + 12 * k, seg, vseg))
            need(0x28 <= voff < len(code), "vector at A5+%d: offset %d is outside CODE %d" % (vfirst + 12 * k, voff, seg))
            need(be("H", code, voff)[0] == MOVEA_L_A1_IND_A5,
                 "CODE %d at %d (a vector's routine, our own code) does not start with MOVE.L (A1),A5" % (seg, voff))
    need(seg_vectors[1][0] + 12 * seg_vectors[1][1] == seg_vectors[2][0], "the vectors of CODE 1 and CODE 2 are not consecutive")
    init_at = seg_vectors[2][0] + 12 * seg_vectors[2][1]
    vectors[init_at] = be("III", img, a5 + init_at)
    need(a5 + init_at + 12 <= len(img), "no room for the init vector")

    # every vector: the same %_segLoader offset (or the init routine's) and the A5 offset
    a5_words = {v[1] for v in vectors.values()}
    need(a5_words == {a5}, "vectors hold A5 offsets %r, expected only %d (CG9)" % (sorted(a5_words), a5))
    seg_first = {v[0] for off, v in vectors.items() if off != init_at}
    need(len(seg_first) == 1, "segment vectors hold different %%_segLoader offsets %r" % (sorted(seg_first),))
    segloader = seg_first.pop()
    need(vectors[init_at][2] == 0 and vectors[init_at][0] != segloader, "the init vector is not a separate routine of the code section")
    code = c["code"]
    # the model %_segLoader hands the caller's A5 on (MOVE.L A5,-(SP)); the init routine starts with the glue
    for what, off, word, text in (("%_segLoader (model)", segloader, MOVE_L_A5_PREDEC_SP, "MOVE.L A5,-(SP)"),
                                  ("init routine (model)", vectors[init_at][0], MOVEA_L_A1_IND_A5, "MOVE.L (A1),A5")):
        need(off % 2 == 0 and off + 2 <= len(code), "%s offset %d is outside the code section" % (what, off))
        need(be("H", code, off)[0] == word, "%s at %d does not start with %s" % (what, off, text))

    # main and init in the loader: vectors of the table
    need(c["main"][0] == 1 and c["init"][0] == 1, "main or init is not in the data section")
    need(c["main"][1] - a5 in vectors and vectors[c["main"][1] - a5][0] == segloader, "main is not a segment vector (CG20)")
    need(c["init"][1] - a5 == init_at, "init is not the init vector")
    main_vec = vectors[c["main"][1] - a5]
    need((main_vec[2] >> 21) & 0x3FF == 1, "main is not in segment 1")

    # the imports: two by name from InterfaceLib, then five from AppearanceLib, then three from NavigationLib, transition vector symbols; the pointers after the vectors
    need(c["libraries"] == [(b"InterfaceLib", 2, 0, 0), (b"AppearanceLib", 5, 2, 0), (b"NavigationLib", 3, 7, 0)],
         "imported libraries (name, symbols, first symbol, options) %r" % (c["libraries"],))
    need(c["symbols"] == [(b"CallUniversalProc", 2), (b"NewGestalt", 2), (b"RegisterAppearanceClient", 2), (b"SetThemeWindowBackground", 2),
                         (b"GetThemeMenuBarHeight", 2), (b"IsThemeInColor", 2), (b"DrawThemeFocusRect", 2),
                         (b"NavLibraryVersion", 2), (b"NavGetDefaultDialogOptions", 2), (b"NavDisposeReply", 2)],
         "imported symbols %r" % (c["symbols"],))
    cup = a5 + init_at + 12
    ng = cup + 4
    need(img[cup:cup + 8] == bytes(8), "an imported pointer does not start as 0 (RT 8-21)")

    # the routine descriptors (Mixed Mode Manager: RoutineDescriptor 12 bytes + RoutineRecord 20 bytes): the callback's
    # with a C-convention procInfo, the selector function's with the Pascal convention the Gestalt Manager calls with
    def descriptor(rd, conv, result, params):
        magic, rver, rflags, rres1, rres2, rsel, rcount = be("HBBIBBH", img, rd)
        pinfo, rres3, isa, rrflags, pdesc, rres4, selector = be("IBBHIII", img, rd + 12)
        need(magic == 0xAAFE, "routine descriptor starts with 0x%04X, not _MixedModeMagic 0xAAFE" % magic)
        need((rver, rflags, rres1, rres2, rsel, rcount) == (7, 0, 0, 0, 0, 0), "routine descriptor header fields are wrong")
        need((rres3, rres4, selector) == (0, 0, 0), "routine record reserved or selector fields are wrong")
        need(isa == 0, "routine record ISA %d, expected kM68kISA (0, CF9)" % isa)
        need(rrflags == 0x04, "routineFlags 0x%X, expected 0x4: absolute, prepared, kUseNativeISA, as MMM Listing 2-5 (CF9)" % rrflags)
        got = (pinfo & 0xF, (pinfo >> 4) & 3, [(pinfo >> sh) & 3 for sh in range(6, 32, 2) if (pinfo >> sh) & 3])
        need(pinfo >> 6 >> 2 * len(got[2]) == 0, "procInfo 0x%X has fields past its parameters" % pinfo)
        need(got == (conv, result, params), "procInfo 0x%X decodes to %r, expected %r (MMM: convention, result size, parameter sizes)" % (pinfo, got, (conv, result, params)))
        vec = pdesc - a5
        need(vec in vectors and (vectors[vec][2] >> 21) & 0x3FF == 1,
             "the descriptor's procDescriptor %d is not a segment 1 transition vector (CF9)" % pdesc)
        need(vec != c["main"][1] - a5, "a descriptor names main")
        return vec

    rd = ng + 4
    rd2 = rd + 32
    reg = rd2 + 32
    stwb = reg + 4
    mbh = stwb + 4
    itic = mbh + 4
    frect = itic + 4
    nver = frect + 4
    nopt = nver + 4
    ndisp = nopt + 4
    qd = ndisp + 4
    need(qd + inc["QD_SPAN"] == len(img), "the AppearanceLib and NavigationLib pointers and the QuickDraw globals do not end the A5 world")
    need(img[reg:] == bytes(len(img) - reg), "an AppearanceLib or NavigationLib pointer or the QuickDraw globals do not start as 0 (RT 8-21)")
    cb = descriptor(rd, 1, 3, [3])          # kCStackBased, 4-byte result, one 4-byte argument
    gn = descriptor(rd2, 0, 2, [3, 3])      # kPascalStackBased, 2-byte result (OSErr), two 4-byte arguments
    need(cb != gn, "both descriptors name the same vector")

    # relocations: exactly the words the loader must fix up
    touched = run_relocs(c["relocs"], len(img))
    want = [(a5 + off + d, k) for off in sorted(vectors) for d, k in ((0, "C"), (4, "D"))]
    want += [(cup, "import 0"), (ng, "import 1"), (rd + 20, "D"), (rd2 + 20, "D"),
             (reg, "import 2"), (stwb, "import 3"), (mbh, "import 4"), (itic, "import 5"), (frect, "import 6"),
             (nver, "import 7"), (nopt, "import 8"), (ndisp, "import 9")]
    need(sorted(touched) == sorted(want), "relocated words differ.\n  got  %r\n  want %r" % (sorted(touched), sorted(want)))

    # the code of the segments (our own): the jump table calls land on entries, and seg2 calls back to seg1
    def entry_for_call(disp, caller):
        rel = disp - 32 - 24 - 2
        need(rel >= 0 and rel % 8 == 0 and rel // 8 < len(entries),
             "CODE %d calls %d(A5), which is not a regular jump table entry address + 2" % (caller, disp))
        return entries[rel // 8][0]

    def jsr_calls(code):
        return [be("h", code, i + 2)[0] for i in range(0x28, len(code) - 3, 2) if be("H", code, i)[0] == JSR_D16_A5]

    calls1 = [entry_for_call(d, 1) for d in jsr_calls(res[("CODE", 1)][1]) if d > 32]
    need(2 in calls1, "CODE 1 has no JSR through the jump table into segment 2")
    calls2 = [entry_for_call(d, 2) for d in jsr_calls(res[("CODE", 2)][1]) if d > 32]
    need(1 in calls2, "CODE 2 has no JSR through the jump table back into segment 1")

    size = res[("SIZE", -1)][1]
    need(len(size) == 10, "SIZE -1 is %d bytes, expected flags word and two longs" % len(size))
    flags, preferred, minimum = struct.unpack(">HII", size)
    need(flags & SIZE_32BIT_COMPATIBLE, "SIZE -1 flags 0x%04X lack is32BitCompatible (0x0080)" % flags)
    need(0 < minimum <= preferred, "SIZE -1 minimum %d and preferred %d are not 0 < min <= preferred" % (minimum, preferred))

    # the numbers the sources were built from
    derived = {
        "A5_OFF": a5, "BELOW_A5": below, "ABOVE_A5": above, "DATA_SIZE": len(img),
        "JT_SEG1_BASE": 56 if entries[0][0] == 1 else None, "JT_SEG2_VALUE": 64 if entries[1][0] == 2 else None,
        "VEC_MAIN": c["main"][1] - a5, "VEC_CB": cb, "VEC_GN": gn, "VEC_INIT": init_at, "G_IMPORT_CUP": cup - a5,
        "G_IMPORT_NG": ng - a5, "RD_OFF": rd - a5, "RD_GN_OFF": rd2 - a5, "G_IMPORT_REG": reg - a5,
        "G_IMPORT_STWB": stwb - a5, "G_IMPORT_MBH": mbh - a5, "G_IMPORT_ITIC": itic - a5, "G_IMPORT_FRECT": frect - a5,
        "G_IMPORT_NVER": nver - a5, "G_IMPORT_NOPT": nopt - a5, "G_IMPORT_NDISP": ndisp - a5,
        "QD_OFF": qd - a5,
        "SEGLOADER_OFF": segloader, "INSTALL_OFF": vectors[init_at][0],
        "SEG1_MAIN": (main_vec[2] & 0x1FFFFF) * 2, "SEG1_CB": (vectors[cb][2] & 0x1FFFFF) * 2,
        "SEG1_GN": (vectors[gn][2] & 0x1FFFFF) * 2,
        "SEG1_BASE": entries[0][1], "SEG2_VALUE": entries[1][1],
    }
    tri = [v for off, v in vectors.items() if off != init_at and (v[2] >> 21) & 0x3FF == 2]
    need(len(tri) == 1, "expected one vector into segment 2, found %d" % len(tri))
    derived["SEG2_TRIPLE"] = (tri[0][2] & 0x1FFFFF) * 2
    for k, v in derived.items():
        need(inc[k] == v, "%s: the file has %r, cfm68k.inc has %r" % (k, v, inc[k]))
    return c, seg_id, second


def main(argv):
    args = argv[1:]
    out = None
    if len(args) == 3 and args[1] == "--extract":
        out = args[2]
        args = args[:1]
    if len(args) != 1:
        sys.exit(__doc__.split("\n\n")[0])
    try:
        res = rsrcfile.parse(open(args[0], "rb").read())
        c, first, second = check(res)
        if out:
            with open(os.path.join(out, "rseg0.bin"), "wb") as f:
                f.write(res[("rseg", first)][1])
            with open(os.path.join(out, "container.bin"), "wb") as f:
                f.write(res[("rseg", second)][1])
        print("structure ok: %s" % ", ".join("%s %d" % k for k in sorted(res)))
    except (Fail, struct.error, ValueError, IndexError) as e:
        sys.exit("check_structure: FAIL: %s" % e)


if __name__ == "__main__":
    main(sys.argv)

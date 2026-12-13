#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Drift guard for the no-import variant of the fixture container (gen_container.container(code, imports=False)).

The C3 loader tests prepare the variant because the production resolver refuses the original's first import,
CallUniversalProc (a procedure-pointer parameter, until Mixed Mode is wired). The variant must stay the original minus
exactly its imports, so this check compares the two built from the committed prebuilt/segloader.bin:
  - the same container header and the code and data sections, byte for byte (sections 0 and 1, both headers);
  - the loader section has no library and no imported symbol, where the original has two libraries and four;
  - the relocation blocks are the original's with the first two RelocSmByImport blocks replaced by one RelocIncrPosition over the
    same eight bytes, and the skip to the last two and those two left out, and nothing else.

usage: check_noimports.py     exit 0 when the variant is the original minus its imports
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_container as g  # noqa: E402

SECTION_HEADERS = 40  # the container header; three 28-byte section headers follow


def parse(blob):
    """Returns (header, [section header bytes], code, data, loader fields) of a container built by gen_container."""
    sections = []
    for i in range(3):
        at = SECTION_HEADERS + 28 * i
        sections.append(blob[at:at + 28])
    fields = [struct.unpack(">iIIIIIBBBB", s) for s in sections]
    code_at, data_at, loader_at = fields[0][5], fields[1][5], fields[2][5]
    loader = blob[loader_at:loader_at + fields[2][4]]
    (main_s, main_o, init_s, init_o, term_s, term_o, libs, syms, rhs, reloc_at, strings_at, hash_at, power, exports) = \
        struct.unpack(">iIiIiIIIIIIIII", loader[:56])
    nblocks = struct.unpack(">HHII", loader[56 + 24 * libs + 4 * syms:][:12])[2]
    blocks = struct.unpack(">%dH" % nblocks, loader[reloc_at:reloc_at + 2 * nblocks])
    return {
        "header": blob[:SECTION_HEADERS], "sections": sections, "fields": fields,
        "code": blob[code_at:code_at + fields[0][4]], "data": blob[data_at:data_at + fields[1][4]],
        "libs": libs, "syms": syms, "entries": (main_s, main_o, init_s, init_o, term_s, term_o), "blocks": blocks,
    }


def main():
    with open(os.path.join(HERE, "prebuilt", "segloader.bin"), "rb") as f:
        code = f.read()
    orig = parse(g.container(code))
    var = parse(g.container(code, imports=False))
    bad = []

    def need(what, ok):
        if not ok:
            bad.append(what)

    need("the container header", orig["header"] == var["header"])
    need("the code section header", orig["sections"][0] == var["sections"][0])
    need("the data section header", orig["sections"][1] == var["sections"][1])
    need("the code section", orig["code"] == var["code"])
    need("the data section (packed)", orig["data"] == var["data"])
    need("the entry vectors", orig["entries"] == var["entries"])
    need("the original has two libraries and four symbols", (orig["libs"], orig["syms"]) == (2, 4))
    need("the variant has no library and no symbol", (var["libs"], var["syms"]) == (0, 0))
    want = []
    skip = (g.RELOC_INCR_POSITION | (8 - 1),)
    blocks = list(orig["blocks"])
    by_import = [b for b in blocks if b >> 9 == g.RELOC_SM_BY_IMPORT >> 9]
    need("the original has exactly four RelocSmByImport blocks", len(by_import) == 4)
    if len(by_import) == 4:
        i, j = blocks.index(by_import[0]), blocks.index(by_import[2])
        need("the first two blocks are adjacent", blocks[i + 1] == by_import[1])
        need("the last two follow a skip over eight bytes at the end", blocks[j - 1] == skip[0] and blocks[j + 1] == by_import[3]
             and j + 2 == len(blocks))
        want = blocks[:i] + list(skip) + blocks[i + 2:j - 1]
    need("the variant's relocations are the original's with the imports skipped", list(var["blocks"]) == want)
    for b in bad:
        print("check_noimports: the variant differs in %s" % b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())

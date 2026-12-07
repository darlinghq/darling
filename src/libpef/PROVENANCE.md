# Provenance

`libpef` is clean-room: written only from "Mac OS Runtime Architectures" (Apple, 1997), chapter 8
"PEF Structure": Listings 8-1 to 8-6, Figures 8-2 to 8-8 and 8-12 to 8-24, Tables 8-1 to 8-7, the
five pattern-initialization opcodes, the loader string table text, the relocation instruction set
and, for the exports, "Exported Symbols" with Listing 8-7 and the hashing functions. The hash word
step (Listing 8-8) is the one place the book gives an algorithm only as code; `pef_exports.c`
restates it as uint32 arithmetic in its own words (G39 records the sign choice, which is a guess).
No PEF binary was disassembled, and none was read while the library was written. Fixtures are built byte by byte in `tests/pef_container.c`,
`tests/pef_pidata.c`, `tests/pef_loader.c`, `tests/pef_reloc.c`, `tests/pef_prepare.c` and
`tests/pef_exports.c` from those listings and figures. Choices the text leaves open are in
`GUESS.tsv`.

`tools/pef_imports.py` (a separate lister of the import table, upstream) was run once on the loader
test fixture as an independent check of the import decoding. Its source was read before the loader
code was written, so the check is weaker than a strictly blind one; every layout choice it shares
with the code is stated in the book text or in a `GUESS.tsv` row.

After the library was written, `tools/pefcheck.c` ran it over PEF files that open-source projects build
with Retro68 (ssheven 0.9.0, Linewren 0.3.2, the PowerPC build of QueryCSV 2023-04-04, OpenRCT2 for Mac OS 9 0.6.0,
AgentChat v101 and six PowerPC examples of Loka 0.0.7: 11 files), each under a licence that permits it (BSD-2-Clause, MIT or GPL-3.0). The tool reads
container data only: the container, section and loader headers, the import and export tables, the hash,
key and string tables and the relocation instructions. It never decodes or prints the bytes of a
code section (libpef copies them to scratch buffers to relocate them), and it prints counts and statuses, no names. The files are not in the tree and
nothing in the library was taken from them.

CFM-68K (`m68k` containers): the code needed no architecture-specific path, because chapter 8 gives one format
and one relocation instruction set for both architectures (G47 to G49). `tests/pef_m68k.c` builds a flattened
CFM-68K shared library byte by byte from RT 8-24 to 8-27 and 9-11 to 9-13 as condensed in `CFM68K.md`; its 68k
instruction words are our own, written from the instruction-set encoding for the test, and are never run there.
No CFM-68K binary was read.

# Provenance

`libpef` is clean-room: written only from "Mac OS Runtime Architectures" (Apple, 1997), chapter 8
"PEF Structure": Listings 8-1 to 8-6, Figures 8-2 to 8-8 and 8-12 to 8-24, Tables 8-1 to 8-7, the
five pattern-initialization opcodes, the loader string table text, the relocation instruction set
and, for the exports, "Exported Symbols" with Listing 8-7 and the hashing functions. The hash word
step (Listing 8-8) is the one place the book gives an algorithm only as code; `pef_exports.c`
restates it as uint32 arithmetic in its own words (G39 records the sign choice, which is a guess).
No PEF binary was read or disassembled. Fixtures are built byte by byte in `tests/pef_container.c`,
`tests/pef_pidata.c`, `tests/pef_loader.c`, `tests/pef_reloc.c`, `tests/pef_prepare.c` and
`tests/pef_exports.c` from those listings and figures. Choices the text leaves open are in
`GUESS.tsv`.

`tools/pef_imports.py` (a separate lister of the import table, upstream) was run once on the loader
test fixture as an independent check of the import decoding. Its source was read before the loader
code was written, so the check is weaker than a strictly blind one; every layout choice it shares
with the code is stated in the book text or in a `GUESS.tsv` row.

# Provenance

`libpef` is clean-room: written only from "Mac OS Runtime Architectures" (Apple, 1997), chapter 8
"PEF Structure": Listings 8-1 and 8-2, Tables 8-1 and 8-2, and the pattern-initialized data
section (Figures 8-2 to 8-5 and the five opcodes). No PEF binary was read or disassembled and
no other implementation was consulted. Fixtures are built byte by byte in `tests/pef_container.c`
and `tests/pef_pidata.c` from those listings and figures. Choices the text leaves open are in `GUESS.tsv`.

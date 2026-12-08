// SPDX-License-Identifier: GPL-3.0-only
// 'itl2' 0, the U.S. string-manipulation resource.
//
// Format: IM: Text, Appendix B, "String-Manipulation Resource (Type 'itl2')", pp. B-34 to B-47: the 64-byte header of
//   Figure B-4 (p. B-36), five sorting hooks, and the word-selection and line-break tables, which are NBreakTables
//   (p. B-44: a 16-byte header, a 256-byte class table, an auxiliary class table, a backward and a forward state
//   table of Figure B-9, p. B-47, whose action bytes are Figure B-10: bit 7 marks the offset, bits 1 to 6 are the
//   next state, state 0 exits).
// Hooks: the U.S. resource has empty hooks (IM: Text pp. B-37, B-43). An empty hook must set the condition codes;
//   Technical Note 178 (TE 07), "Itl2 hooks", shows the default hook returning EQ, which means normal processing:
//   CMP.W D0,D0 ($B040), RTS ($4E75).
// Word-break tables: the classes are Table B-6 (p. B-48) and the states of the word-selection forward table are
//   Table B-7 (pp. B-48, B-49); Figure B-11 (p. B-50) fixes two examples ("UH-327" selects "UH", "UH-oh." selects
//   "UH-oh"). The transitions, the backward tables and the line-break tables are Darling's own, see PROVENANCE.md
//   (ITL-2). The type list, class array, case and strip tables are optional (p. B-35) and are not written.
// Each state row is 12 action bytes, one per class: break, nonBreak, letter, number, midLetter, midLetNum, preNum,
//   postNum, midNum, preMidNum, blank, cr.

data 'itl2' (0, "US string manipulation") {
    $"0040"  // offset to init hook
    $"0044"  // offset to fetch hook
    $"0048"  // offset to vernier hook
    $"004C"  // offset to project hook
    $"FFFF"  // itl2 version flag: 6.0.4 or newer format
    $"0050"  // offset to exit hook
    $"0000"  // offset to type list
    $"0000"  // offset to class array
    $"0000"  // offset to uppercase list
    $"0000"  // offset to lowercase list
    $"0000"  // offset to uppercase strip list
    $"0054"  // offset to word-selection table
    $"029E"  // offset to line-break table
    $"0000"  // offset to strip list
    $"0001"  // version
    $"0001"  // format code: 1, the 7.0 header
    $"0004"  // length of init hook
    $"0004"  // length of fetch hook
    $"0004"  // length of vernier hook
    $"0004"  // length of project hook
    $"0000"  // (reserved)
    $"0004"  // length of exit hook
    $"0000"  // length of type list
    $"0000"  // length of class array
    $"0000"  // length of uppercase list
    $"0000"  // length of lowercase list
    $"0000"  // length of uppercase strip list
    $"024A"  // length of word-selection table
    $"01A2"  // length of line-break table
    $"0000"  // length of strip list
    $"0000"  // offset to script run table
    $"0000"  // length of script run table
    $"B040 4E75"  // init hook: CMP.W D0,D0 (condition codes EQ), RTS
    $"B040 4E75"  // fetch hook: CMP.W D0,D0 (condition codes EQ), RTS
    $"B040 4E75"  // vernier hook: CMP.W D0,D0 (condition codes EQ), RTS
    $"B040 4E75"  // project hook: CMP.W D0,D0 (condition codes EQ), RTS
    $"B040 4E75"  // exit hook: CMP.W D0,D0 (condition codes EQ), RTS
    /* word-selection table: an NBreakTable, 16-byte header, class table, auxiliary class table (one word),
       backward state table, forward state table */
    $"80 00 00 01 00 10 01 10 01 12 01 AE 00 00 02 4A"  // word selection +0
    $"0A 00 00 00 00 00 00 00 00 0A 00 00 00 0B 00 00"  // word selection +16
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // word selection +32
    $"0A 00 00 00 06 07 00 05 00 00 00 00 08 04 09 00"  // word selection +48
    $"03 03 03 03 03 03 03 03 03 03 00 00 00 00 00 00"  // word selection +64
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // word selection +80
    $"02 02 02 02 02 02 02 02 02 02 02 00 00 00 00 00"  // word selection +96
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // word selection +112
    $"02 02 02 02 02 02 02 02 02 02 02 00 00 00 00 00"  // word selection +128
    $"02 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // word selection +144
    $"02 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // word selection +160
    $"00 00 07 06 00 00 00 02 00 00 00 02 02 00 02 02"  // word selection +176
    $"00 00 00 00 06 02 00 00 00 02 00 02 02 02 02 02"  // word selection +192
    $"00 00 00 00 02 00 00 00 00 00 01 02 02 02 02 02"  // word selection +208
    $"00 00 00 00 00 05 00 00 02 02 08 06 00 00 02 02"  // word selection +224
    $"00 00 00 00 07 02 02 02 02 02 02 02 02 02 02 02"  // word selection +240
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // word selection +256
    $"00 00 00 00 00 18 00 24 00 30 00 3C 00 48 00 54"  // word selection +272
    $"00 60 00 6C 00 78 00 84 00 90 80 82 84 86 80 80"  // word selection +288
    $"80 80 80 80 8C 80 00 00 84 84 0E 0E 00 00 00 0E"  // word selection +304
    $"00 00 00 00 84 86 00 12 80 00 12 12 00 00 00 00"  // word selection +320
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // word selection +336
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // word selection +352
    $"8C 00 00 00 84 00 00 00 00 00 00 00 00 00 00 00"  // word selection +368
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 86 00 00"  // word selection +384
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // word selection +400
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // word selection +416
    $"00 18 00 24 00 30 00 3C 00 48 00 54 00 60 00 6C"  // word selection +432
    $"00 78 00 84 00 90 88 82 84 86 88 88 8A 88 88 8A"  // word selection +448
    $"8C 94 00 90 84 84 0E 0E 00 00 00 0E 00 00 00 90"  // word selection +464
    $"84 86 00 12 00 88 12 12 00 00 00 90 00 00 00 00"  // word selection +480
    $"00 00 00 00 00 00 00 90 00 86 00 00 00 00 00 00"  // word selection +496
    $"00 00 00 96 00 00 00 00 00 00 00 00 8C 00 00 00"  // word selection +512
    $"84 00 00 00 00 00 00 00 00 00 00 90 84 86 00 00"  // word selection +528
    $"00 00 00 00 00 00 00 00 00 86 00 00 00 00 00 00"  // word selection +544
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 96"  // word selection +560
    $"00 00 00 00 00 00 00 00 8C 00"  // word selection +576
    /* line-break table */
    $"80 00 00 01 00 10 01 10 01 12 01 5A 00 00 01 A2"  // line break +0
    $"0A 00 00 00 00 00 00 00 00 0A 00 00 00 0B 00 00"  // line break +16
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // line break +32
    $"0A 00 00 00 06 07 00 05 00 00 00 00 08 04 09 00"  // line break +48
    $"03 03 03 03 03 03 03 03 03 03 00 00 00 00 00 00"  // line break +64
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // line break +80
    $"02 02 02 02 02 02 02 02 02 02 02 00 00 00 00 00"  // line break +96
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // line break +112
    $"02 02 02 02 02 02 02 02 02 02 02 00 00 00 00 00"  // line break +128
    $"02 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // line break +144
    $"02 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // line break +160
    $"00 00 07 06 00 00 00 02 00 00 00 02 02 00 02 02"  // line break +176
    $"00 00 00 00 06 02 00 00 00 02 00 02 02 02 02 02"  // line break +192
    $"00 00 00 00 02 00 00 00 00 00 01 02 02 02 02 02"  // line break +208
    $"00 00 00 00 00 05 00 00 02 02 08 06 00 00 02 02"  // line break +224
    $"00 00 00 00 07 02 02 02 02 02 02 02 02 02 02 02"  // line break +240
    $"00 02 02 02 02 02 02 02 02 02 02 02 02 02 02 02"  // line break +256
    $"00 00 00 00 00 0C 00 18 00 24 00 30 00 3C 84 84"  // line break +272
    $"84 84 84 84 84 84 84 84 88 80 84 84 84 84 00 84"  // line break +288
    $"84 84 84 84 00 00 00 00 00 00 00 00 00 00 00 00"  // line break +304
    $"00 00 84 84 84 84 84 84 84 84 84 84 88 00 00 00"  // line break +320
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 0C 00 18"  // line break +336
    $"00 24 00 30 00 3C 84 84 84 84 86 84 84 84 84 84"  // line break +352
    $"88 8A 84 84 84 84 86 84 84 84 84 84 88 8A 00 00"  // line break +368
    $"00 00 86 00 00 00 00 00 88 8A 00 00 00 00 00 00"  // line break +384
    $"00 00 00 00 88 00 00 00 00 00 00 00 00 00 00 00"  // line break +400
    $"00 00"  // line break +416
};

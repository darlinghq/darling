// SPDX-License-Identifier: GPL-3.0-only
// 'itl4' 0, the U.S. tokens resource.
//
// Format: IM: Text, Appendix B, "Tokens Resource (Type 'itl4')", pp. B-50 to B-58 (NItl4Rec, the token table, the
//   untoken table, the number parts table and the whitespace table).
// Values: the token codes are IM: Text, Script Manager, "Token Codes", pp. 6-58 to 6-61 and the summary; the character
//   codes of the symbols are Standard Roman, IM: Text, Appendix A, Table A-3 (pp. A-9 to A-16); the number parts and
//   the untoken strings are the U.S. ones in IM: Text, Text Utilities, Tables 5-9 to 5-12 (pp. 5-41 to 5-43), and
//   the ":=" example of the untoken table (p. B-55). What is not stated is Darling's own, see PROVENANCE.md
//   (ITL-3 to ITL-5).

data 'itl4' (0, "US tokens") {
    $"0000"  // flags (reserved)
    $"69746C34"  // resourceType 'itl4'
    $"0000"  // resourceNum
    $"0001"  // version
    $"0000"  // format
    $"0000"  // resHeader (reserved)
    $"00000000"  // resHeader2 (reserved)
    $"0006"  // numTables
    $"00000044"  // mapOffset: token table
    $"00000000"  // strOffset: no token-string copy routine
    $"00000000"  // fetchOffset: no extension-fetching routine (1-byte script)
    $"00000144"  // unTokenOffset
    $"0000026B"  // defPartsOffset
    $"00000317"  // whtSpListOffset
    $"00000000 00000000"  // resOffset7, resOffset8 (reserved)
    $"0000 0000 0000"  // resLength1-3 (reserved)
    $"0127"  // unTokenLength
    $"00AC"  // defPartsLength
    $"000C"  // whtSpListLength
    $"0000 0000"  // resLength7, resLength8 (reserved)
    /* token table: one token code per character code, 16 characters per row */
    $"00 00 00 00 00 00 00 00 00 01 00 00 00 06 00 00"  // character codes $00-$0F
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // character codes $10-$1F
    $"01 2B 33 45 46 36 39 34 10 11 1A 18 2D 19 2E 1D"  // character codes $20-$2F
    $"05 05 05 05 05 05 05 05 05 05 44 35 1F 21 20 3C"  // character codes $30-$3F
    $"3A 04 04 04 04 04 04 04 04 04 04 04 04 04 04 04"  // character codes $40-$4F
    $"04 04 04 04 04 04 04 04 04 04 04 12 1E 13 37 38"  // character codes $50-$5F
    $"00 04 04 04 04 04 04 04 04 04 04 04 04 04 04 04"  // character codes $60-$6F
    $"04 04 04 04 04 04 04 04 04 04 04 14 3B 15 2C 00"  // character codes $70-$7F
    $"04 04 04 04 04 04 04 04 04 04 04 04 04 04 04 04"  // character codes $80-$8F
    $"04 04 04 04 04 04 04 04 04 04 04 04 04 04 04 04"  // character codes $90-$9F
    $"00 00 00 00 00 00 00 04 00 00 00 00 00 28 04 04"  // character codes $A0-$AF
    $"43 1C 23 25 00 41 00 3F 42 3D 40 04 04 04 04 04"  // character codes $B0-$BF
    $"00 00 00 3E 04 00 00 16 17 4D 47 04 04 04 04 04"  // character codes $C0-$CF
    $"00 00 2F 30 31 32 1B 00 04 04 48 49 4A 4B 04 04"  // character codes $D0-$DF
    $"00 4E 00 00 4C 04 04 04 04 04 04 04 04 04 04 04"  // character codes $E0-$EF
    $"00 04 04 04 04 04 00 00 00 00 00 00 00 00 00 00"  // character codes $F0-$FF
    /* untoken table: length, lastToken, offsets of the Pascal strings for tokens 0-78, then the strings */
    $"01 27 00 4E 00 A2 00 A2 00 A2 00 A2 00 A2 00 A2"  // untoken table +0
    $"00 A2 00 A2 00 A2 00 A2 00 A2 00 A2 00 A2 00 A2"  // untoken table +16
    $"00 A2 00 A2 00 A3 00 A5 00 A7 00 A9 00 AB 00 AD"  // untoken table +32
    $"00 AF 00 B1 00 B3 00 B5 00 B7 00 B9 00 BB 00 BD"  // untoken table +48
    $"00 BF 00 C1 00 C3 00 C5 00 C7 00 CA 00 CC 00 CF"  // untoken table +64
    $"00 D1 00 D4 00 D7 00 D9 00 DC 00 DF 00 E1 00 E3"  // untoken table +80
    $"00 E5 00 E7 00 E9 00 EB 00 ED 00 EF 00 F1 00 F3"  // untoken table +96
    $"00 F5 00 F7 00 F9 00 FB 00 FD 00 FF 01 01 01 03"  // untoken table +112
    $"01 05 01 07 01 09 01 0B 01 0D 01 0F 01 11 01 13"  // untoken table +128
    $"01 15 01 17 01 19 01 1B 01 1D 01 1F 01 21 01 23"  // untoken table +144
    $"01 25 00 01 28 01 29 01 5B 01 5D 01 7B 01 7D 01"  // untoken table +160
    $"C7 01 C8 01 2B 01 2D 01 2A 01 D6 01 B1 01 2F 01"  // untoken table +176
    $"5C 01 3C 01 3E 01 3D 02 3C 3D 01 B2 02 3E 3D 01"  // untoken table +192
    $"B3 02 3D 3D 02 3A 3D 01 AD 02 3C 3E 02 21 3D 01"  // untoken table +208
    $"21 01 7E 01 2C 01 2E 01 D2 01 D3 01 D4 01 D5 01"  // untoken table +224
    $"22 01 27 01 3B 01 25 01 5E 01 5F 01 26 01 40 01"  // untoken table +240
    $"7C 01 3F 01 B9 01 C3 01 B7 01 BA 01 B5 01 B8 01"  // untoken table +256
    $"B0 01 3A 01 23 01 24 01 CA 01 DA 01 DB 01 DC 01"  // untoken table +272
    $"DD 01 E4 01 C9 01 E1"  // untoken table +288
    /* number parts table: version, 31 wide characters, E+, E-, negative-exponent E+, alternate digits, reserved */
    $"00 01 00 27 00 27 00 5E 00 CA 00 23 00 30 00 25"  // number parts +0
    $"00 2B 00 2D 00 2C 00 00 00 3B 00 5C 00 2E 00 00"  // number parts +16
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // number parts +32
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // number parts +48
    $"00 01 00 45 00 2B 00 00 00 00 00 00 00 00 00 00"  // number parts +64
    $"00 00 00 00 00 00 00 01 00 45 00 2D 00 00 00 00"  // number parts +80
    $"00 00 00 00 00 00 00 00 00 00 00 00 00 01 00 45"  // number parts +96
    $"00 2B 00 00 00 00 00 00 00 00 00 00 00 00 00 00"  // number parts +112
    $"00 00 00 09 00 30 00 31 00 32 00 33 00 34 00 35"  // number parts +128
    $"00 36 00 37 00 38 00 39 00 00 00 00 00 00 00 00"  // number parts +144
    $"00 00 00 00 00 00 00 00 00 00 00 00"  // number parts +160
    /* whitespace table: length, count, offsets, then the Pascal strings (space, tab) */
    $"00 0C 00 02 00 08 00 0A 01 20 01 09"  // whitespace table
};

// SPDX-License-Identifier: GPL-3.0-only
// 'PAT#' 0, the system pattern list that GetIndPattern reads (sysPatListID = 0).
//
// Format: 2-byte count, then 8 bytes per pattern, top row first, the leftmost pixel in the high bit
//   (IM Volume I, Toolbox Utilities, "Formats of Miscellaneous Resources", p. I-476; GetIndPattern, p. I-473,
//   index 1 to the count).
// Programs use the list by position (a paint program's fills), so each position has the role the pattern at that
//   position has in Inside Macintosh: Imaging With QuickDraw, Figure 3-28, "Standard patterns": black, the grays,
//   white, lines in each direction, grids, bricks, dots and so on, of similar lightness. The drawings are Darling's
//   own; no bytes come from a System file or a Mac. Black (1), dark gray (3), gray (4), white (20) and light gray
//   (23) are the QuickDraw globals black, dkGray, gray, white and ltGray. See PROVENANCE.md.

data 'PAT#' (0, "Darling standard patterns") {
    $"0026"  // count: 38 patterns
    $"FF FF FF FF FF FF FF FF"  //  1 black (QuickDraw black)
    $"BB FF EE FF BB FF EE FF"  //  2 black, few white dots
    $"77 DD 77 DD 77 DD 77 DD"  //  3 dark gray (QuickDraw dkGray)
    $"AA 55 AA 55 AA 55 AA 55"  //  4 gray (QuickDraw gray)
    $"55 FF 55 FF 55 FF 55 FF"  //  5 dark, white dots in rows and columns
    $"BB BB BB BB BB BB BB BB"  //  6 dark, thin white vertical lines
    $"77 EE DD BB 77 EE DD BB"  //  7 dark, thin white rising diagonals
    $"88 88 88 88 88 88 88 88"  //  8 vertical lines, wide apart
    $"C6 C6 30 30 1B 1B E0 E0"  //  9 irregular small blocks
    $"80 10 02 20 04 40 08 01"  // 10 scattered dots
    $"FF 88 88 88 FF 88 88 88"  // 11 fine grid
    $"FF 80 80 80 FF 08 08 08"  // 12 bricks
    $"80 00 00 00 08 00 00 00"  // 13 very few dots
    $"80 40 00 00 00 02 04 00"  // 14 short slanted dashes
    $"38 44 82 82 82 44 38 01"  // 15 rings
    $"3F 3E EC E1 F3 E3 CE 1E"  // 16 dark basket weave
    $"81 42 24 18 18 18 00 FF"  // 17 branching lattice
    $"88 55 22 00 88 55 22 00"  // 18 zigzags
    $"EF EF EF 00 EF EF EC EC"  // 19 dark plaid
    $"00 00 00 00 00 00 00 00"  // 20 white (QuickDraw white)
    $"80 00 08 00 80 00 08 00"  // 21 few dots
    $"88 00 22 00 88 00 22 00"  // 22 light dots on a diamond lattice
    $"88 22 88 22 88 22 88 22"  // 23 light gray (QuickDraw ltGray)
    $"AA 00 AA 00 AA 00 AA 00"  // 24 dots in rows and columns
    $"FF 00 FF 00 FF 00 FF 00"  // 25 horizontal lines, close
    $"11 22 44 88 11 22 44 88"  // 26 thin rising diagonals, close
    $"FF 00 00 00 FF 00 00 00"  // 27 horizontal lines, wide apart
    $"01 02 04 08 10 20 40 80"  // 28 thin rising diagonals, wide apart
    $"AA 00 80 00 80 00 80 00"  // 29 dotted grid
    $"FF 80 80 80 80 80 80 80"  // 30 wide grid
    $"90 21 42 84 09 12 24 48"  // 31 double rising diagonals
    $"88 55 22 00 22 00 00 00"  // 32 zigzag with dots
    $"00 10 28 00 00 01 82 00"  // 33 small chevrons
    $"80 80 40 30 0C 02 01 01"  // 34 wavy curves
    $"81 81 42 3C 18 18 24 C3"  // 35 fish scales
    $"FF 55 08 10 20 40 00 AA"  // 36 slanted stripe between dotted bands
    $"70 D8 F8 70 07 0D 0F 07"  // 37 balls
    $"08 14 2A 55 AA 54 28 10"  // 38 checkered diamonds
};

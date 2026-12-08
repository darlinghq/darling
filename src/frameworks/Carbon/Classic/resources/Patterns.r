// SPDX-License-Identifier: GPL-3.0-only
// 'PAT#' 0, the system pattern list that GetIndPattern reads (sysPatListID = 0).
//
// Format: 2-byte count, then 8 bytes per pattern, top row first, the leftmost pixel in the high bit
//   (IM Volume I, Toolbox Utilities, "Formats of Miscellaneous Resources", p. I-476; GetIndPattern, p. I-473,
//   index 1 to the count).
// Contents: Darling's own. Inside Macintosh shows the System file's list only as a picture (Figure 3, p. I-473),
//   so these 38 patterns are not that set and are not in that order. They are computed from the formulas in the
//   comments (a 4 by 4 ordered dither at 17 levels, then stripes, diagonals, grids and dots; x is the column and
//   y the row, both counted from 0 in the 8 by 8 cell). See PROVENANCE.md.
//   Dither level k is black where Bayer4[y % 4][x % 4] < k, Bayer4 = {{0,8,2,10}, {12,4,14,6}, {3,11,1,9}, {15,7,13,5}}.
//   Lines are black where (y or x) % period < thickness; diagonals where (x - y) or (x + y) % period < thickness.

data 'PAT#' (0, "Darling standard patterns") {
    $"0026"  // count: 38 patterns
    $"00 00 00 00 00 00 00 00"  //  1 dither level 0/16
    $"88 00 00 00 88 00 00 00"  //  2 dither level 1/16
    $"88 00 22 00 88 00 22 00"  //  3 dither level 2/16
    $"AA 00 22 00 AA 00 22 00"  //  4 dither level 3/16
    $"AA 00 AA 00 AA 00 AA 00"  //  5 dither level 4/16
    $"AA 44 AA 00 AA 44 AA 00"  //  6 dither level 5/16
    $"AA 44 AA 11 AA 44 AA 11"  //  7 dither level 6/16
    $"AA 55 AA 11 AA 55 AA 11"  //  8 dither level 7/16
    $"AA 55 AA 55 AA 55 AA 55"  //  9 dither level 8/16
    $"EE 55 AA 55 EE 55 AA 55"  // 10 dither level 9/16
    $"EE 55 BB 55 EE 55 BB 55"  // 11 dither level 10/16
    $"FF 55 BB 55 FF 55 BB 55"  // 12 dither level 11/16
    $"FF 55 FF 55 FF 55 FF 55"  // 13 dither level 12/16
    $"FF DD FF 55 FF DD FF 55"  // 14 dither level 13/16
    $"FF DD FF 77 FF DD FF 77"  // 15 dither level 14/16
    $"FF FF FF 77 FF FF FF 77"  // 16 dither level 15/16
    $"FF FF FF FF FF FF FF FF"  // 17 dither level 16/16
    $"FF 00 FF 00 FF 00 FF 00"  // 18 horizontal lines, period 2, 1 thick
    $"FF 00 00 00 FF 00 00 00"  // 19 horizontal lines, period 4, 1 thick
    $"FF FF 00 00 FF FF 00 00"  // 20 horizontal lines, period 4, 2 thick
    $"FF FF 00 00 00 00 00 00"  // 21 horizontal lines, period 8, 2 thick
    $"AA AA AA AA AA AA AA AA"  // 22 vertical lines, period 2, 1 thick
    $"88 88 88 88 88 88 88 88"  // 23 vertical lines, period 4, 1 thick
    $"CC CC CC CC CC CC CC CC"  // 24 vertical lines, period 4, 2 thick
    $"C0 C0 C0 C0 C0 C0 C0 C0"  // 25 vertical lines, period 8, 2 thick
    $"88 44 22 11 88 44 22 11"  // 26 diagonal down-right, period 4, 1 thick
    $"CC 66 33 99 CC 66 33 99"  // 27 diagonal down-right, period 4, 2 thick
    $"80 40 20 10 08 04 02 01"  // 28 diagonal down-right, period 8, 1 thick
    $"E0 70 38 1C 0E 07 83 C1"  // 29 diagonal down-right, period 8, 3 thick
    $"88 11 22 44 88 11 22 44"  // 30 diagonal up-right, period 4, 1 thick
    $"CC 99 33 66 CC 99 33 66"  // 31 diagonal up-right, period 4, 2 thick
    $"80 01 02 04 08 10 20 40"  // 32 diagonal up-right, period 8, 1 thick
    $"E0 C1 83 07 0E 1C 38 70"  // 33 diagonal up-right, period 8, 3 thick
    $"FF 88 88 88 FF 88 88 88"  // 34 grid, spacing 4
    $"FF 80 80 80 80 80 80 80"  // 35 grid, spacing 8
    $"CC CC 00 00 CC CC 00 00"  // 36 2 by 2 squares, spacing 4
    $"AA 00 00 00 AA 00 00 00"  // 37 dots, 2 by 4
    $"FF 80 80 80 FF 08 08 08"  // 38 bricks
};

// SPDX-License-Identifier: GPL-3.0-only
// 'PAT#' 0, the system pattern list that GetIndPattern reads (sysPatListID = 0).
//
// Format: 2-byte count, then 8 bytes per pattern, top row first, the leftmost pixel in the high bit
//   (IM Volume I, Toolbox Utilities, "Formats of Miscellaneous Resources", p. I-476; GetIndPattern, p. I-473,
//   index 1 to the count).
// Programs use the list by position (a paint program's fills), so each position has the role the pattern at that
//   position has in Inside Macintosh: Imaging With QuickDraw, Figure 3-28, "Standard patterns": black, the grays,
//   white, lines in each direction, grids, bricks, dots, ornaments and so on, of similar lightness.
// Every pattern follows the rule in its comment, with sizes and phases chosen for Darling; the figure gave the role
//   only, and nothing comes from a System file or a Mac. x is the column and y the row, both counted from 0 in the
//   8 by 8 cell. Black (1), dark gray (3), gray (4), white (20) and light gray (23) are the QuickDraw globals black,
//   dkGray, gray, white and ltGray. See PROVENANCE.md.

data 'PAT#' (0, "Darling standard patterns") {
    $"0026"  // count: 38 patterns
    $"FF FF FF FF FF FF FF FF"  //  1 black, the QuickDraw global: every pixel
    $"BB FF DD FF EE FF 77 FF"  //  2 black but for a white pixel where y even and x = 1 + y / 2 (mod 4)
    $"77 DD 77 DD 77 DD 77 DD"  //  3 the QuickDraw global dkGray
    $"AA 55 AA 55 AA 55 AA 55"  //  4 the QuickDraw global gray
    $"FF AA FF AA FF AA FF AA"  //  5 white where x and y are both odd, black elsewhere
    $"DD DD DD DD DD DD DD DD"  //  6 vertical lines: black unless x mod 4 = 2
    $"BB 77 EE DD BB 77 EE DD"  //  7 rising diagonals: black unless (x + y) mod 4 = 1
    $"22 22 22 22 22 22 22 22"  //  8 vertical lines, black where x mod 4 = 2
    $"CC CC C3 C3 FF FF F0 F0"  //  9 2 by 2 blocks (i, j), black where (i + 2j + floor(ij / 2)) is even
    $"04 80 10 02 40 08 01 20"  // 10 one dot in each row, at x = (3y + 5) mod 8
    $"44 FF 44 44 44 FF 44 44"  // 11 grid: black where x mod 4 = 1 or y mod 4 = 1
    $"20 20 20 FF 02 02 02 FF"  // 12 bricks: joint rows y mod 4 = 3, upright joints at x = 2, and 6 in the other course
    $"00 20 00 00 00 02 00 00"  // 13 two dots a cell, at (2, 1) and (6, 5)
    $"00 01 80 00 00 10 08 00"  // 14 dashes: black where (x - y) mod 8 = 6 and y mod 4 is 1 or 2
    $"18 66 42 81 81 42 66 18"  // 15 rings: 7 < squared distance from (3.5, 3.5) <= 13
    $"FB FB 0B FB BF BF B0 BF"  // 16 weave: 4 by 4 tiles, black but for one white line, lying or standing in turn
    $"01 82 44 28 10 10 10 10"  // 17 a Y: a stem at x = 3 from y = 4 down, two arms rising from it
    $"11 E0 00 0E 11 E0 00 0E"  // 18 waves: black where y - round(1.5 sin(2 pi x / 8 + 1)) is a multiple of 4
    $"BF B3 B3 BF BF 00 BF BF"  // 19 plaid: black but for the lines x = 1 and y = 5 and the square x, y in 4..5, 1..2
    $"00 00 00 00 00 00 00 00"  // 20 white, the QuickDraw global: no pixel
    $"00 44 00 00 00 44 00 00"  // 21 dots at (1, 1), (5, 1), (1, 5), (5, 5)
    $"88 00 22 00 88 00 22 00"  // 22 dots where y even and x mod 4 = (y / 2) mod 2 * 2
    $"88 22 88 22 88 22 88 22"  // 23 the QuickDraw global ltGray
    $"00 55 00 55 00 55 00 55"  // 24 dots where x and y are both odd
    $"00 FF 00 FF 00 FF 00 FF"  // 25 horizontal lines, black where y is odd
    $"22 44 88 11 22 44 88 11"  // 26 rising diagonals, black where (x + y) mod 4 = 2
    $"00 00 FF 00 00 00 FF 00"  // 27 horizontal lines, black where y mod 4 = 2
    $"04 08 10 20 40 80 01 02"  // 28 rising diagonals, black where (x + y) mod 8 = 5
    $"00 55 00 40 00 40 00 40"  // 29 dotted grid: every other pixel of the lines x = 1 and y = 1
    $"10 10 10 FF 10 10 10 10"  // 30 wide grid: black where x = 3 or y = 3
    $"48 90 21 42 84 09 12 24"  // 31 paired rising diagonals: (x + y) mod 8 is 1 or 4
    $"00 10 28 44 82 01 00 22"  // 32 zigzag y = 1 + |(x + 1) mod 8 - 4|, and dots at y = 7 where x mod 4 = 2
    $"00 40 A0 00 00 04 0A 00"  // 33 two small chevrons, with their points at (1, 1) and (5, 5)
    $"80 20 08 08 08 08 08 02"  // 34 wavy diagonal: x = y + round(1.5 sin(2 pi y / 8)) (mod 8)
    $"02 00 05 F8 20 00 50 8F"  // 35 scales: half ellipses 4 high and 8 wide, each course shifted by half
    $"FF 60 81 06 00 55 00 00"  // 36 line at y = 0, a slant (x + 2y) mod 8 = 3 below it, dots at y = 5 where x is odd
    $"8F 47 07 07 88 F4 F0 F0"  // 37 balls: white discs about (2, 2) and (6, 6) on black, each with a black highlight
    $"10 28 54 AA 55 2A 14 08"  // 38 diamonds |2x - 7| + |2y - 7| <= 8, every other pixel
};

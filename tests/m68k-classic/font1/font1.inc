| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the bitmap font fixture font1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewWindow, 0xA913
	.set _SetPort, 0xA873
	.set _EraseRect, 0xA8A3
	.set _PaintRect, 0xA8A2
	.set _MoveTo, 0xA893
	.set _GetPen, 0xA89A
	.set _GetCPixel, 0xAA17
	.set _TextFont, 0xA887
	.set _TextMode, 0xA889
	.set _TextSize, 0xA88A
	.set _GetFontInfo, 0xA88B
	.set _StringWidth, 0xA88C
	.set _CharWidth, 0xA88D
	.set _DrawChar, 0xA883
	.set _DrawString, 0xA884
	.set _TextWidth, 0xA886

	.set FONT_FAMILY, 200		| the family of the font resource of our own: FONT 25609 (200 * 128 + 9, size 9)
	.set FONT_SIZE, 9

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5).
	.set G_QD_THEPORT, -4
	.set G_RECORD, -184		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_FONTINFO, -192		| a FontInfo, 8 bytes
	.set G_PEN, -196		| a Point
	.set G_RGB, -202		| an RGBColor, 6 bytes
	.set G_PB, -330			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 336
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file FONT1.result.
	.set R_MAGIC, 0			| 'FNT1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_PENAFTER, 6		| word: pen.h after DrawChar('A') from h = 20 (the advance of A is 4)
	.set R_GLYPHA, 8		| long: the 12 pixels of glyph A (3 wide, 4 high, from (20, 27)), one bit each, row by row, 1 = black
	.set R_GLYPHC, 12		| long: the 8 pixels of glyph C (2 wide, 4 high, from (25, 27) after offset 1) plus pixel (24, 27) in the bit above
	.set R_STRWIDTH, 16		| word: StringWidth('ABC')
	.set R_CHARWIDTH, 18		| word: CharWidth('C')
	.set R_ASCENT, 20		| words: GetFontInfo ascent, descent, widMax, leading
	.set R_DESCENT, 22
	.set R_WIDMAX, 24
	.set R_LEADING, 26
	.set R_MISSING, 28		| long: the 12 pixels drawn for 'Z', which the font does not have (its missing glyph, 3 wide, 4 high)
	.set R_PENMISS, 32		| word: pen.h after the missing glyph, from h = 60 (the advance of the missing glyph is 4)
	.set R_COPY, 34			| word: two pixels after srcCopy over black: (41, 27) is the background of the glyph, (42, 27) its ink: bit 1 = (41,27) black, bit 0 = (42,27) black
	.set R_TEXTWIDTH, 36		| word: TextWidth of 'CAB' (3 + 4 + 4)
	.set RECORD_SIZE, 40
	.set RECORD_MAGIC, 0x464E5431

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the string traps fixture strings1 (our own source, GNU as syntax for m68k-elf). Trap words: _CmpString 0xA03C, _RelString 0xA050 and
| _UprString 0xA054 with the modifiers ,MARKS (bit 9, 0x200) and ,CASE (bit 10, 0x400): Inside Macintosh: Text, Chapter 5 (EqualString,
| RelString, UpperString). The others are the generated ones of tools/classic-gen (Multiversal, MIT).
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
	.set _CmpString, 0xA03C
	.set _CmpString_MARKS, 0xA23C
	.set _CmpString_CASE, 0xA43C
	.set _RelString, 0xA050
	.set _RelString_CASE, 0xA450
	.set _UprString, 0xA054
	.set _UprString_MARKS, 0xA254

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -200		| the result record, RECORD_SIZE bytes
	.set G_BUF, -216		| a copy of the text for _UprString
	.set G_PB, -344			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 352
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file STRINGS1.result.
	.set R_MAGIC, 0			| 'STR1'
	.set R_STAGE, 4			| word: the number of the last check that was reached
	.set R_C0, 8			| long: _CmpString "Cafe" "CAFE" (no modifier: case is ignored): 0
	.set R_C1, 12			| long: the same with ,CASE: 1
	.set R_C2, 16			| long: "ab" "abc": 1
	.set R_C3, 20			| long: "caf" + e acute, "cafe" with ,MARKS: 1
	.set R_C4, 24			| long: the same with no modifier (marks are ignored): 0
	.set R_R0, 28			| long: _RelString "abc" "abd": -1
	.set R_R1, 32			| long: "abd" "abc": 1
	.set R_R2, 36			| long: "abc" "ABC": 0
	.set R_R3, 40			| long: "abc" "ABC" with ,CASE: 1
	.set R_R4, 44			| long: the ligature ae and "a": 1
	.set R_R5, 48			| long: the ligature ae and "b": 1 (the order is that of the codes of the letters made upper case)
	.set R_U0, 52			| long: _UprString of "abc" + e acute (4 bytes): "ABC" + E acute
	.set R_U1, 56			| long: the same with ,MARKS: "ABCE"
	.set RECORD_SIZE, 60
	.set RECORD_MAGIC, 0x53545231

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

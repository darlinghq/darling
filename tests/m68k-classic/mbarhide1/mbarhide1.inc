| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the menu bar fixture mbarhide1 (our own source, GNU as syntax for m68k-elf)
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
	.set _NewCWindow, 0xAA45
	.set _NewMenu, 0xA931
	.set _AppendMenu, 0xA933
	.set _InsertMenu, 0xA935
	.set _DrawMenuBar, 0xA937
	.set _FindWindow, 0xA92C
	.set _MenuKey, 0xA93E
	.set _HiliteMenu, 0xA938
	.set _Button, 0xA974

	.set MBARHEIGHT, 0x0BAA		| the low-memory global

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_PB, -500			| an HFS parameter block, 128 bytes
	.set G_WINDOW, -504
	.set G_FOUND, -508
	.set G_RECT, -516
	.set BELOW_A5, 520
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MBARHIDE1.result: the magic and the stage, then for the menu bar shown, hidden by the
| program and shown again, a state each of STATE_LENGTH bytes
	.set R_MAGIC, 0			| 'MBH1'
	.set R_STAGE, 4			| word
	.set R_STATES, 6
	.set S_HEIGHT, 0		| word: MBarHeight
	.set S_PART, 2			| word: FindWindow's answer for a point of the menu bar's place
	.set S_OURS, 4			| word: 1 when the window it gave is the program's
	.set S_KEY, 6			| long: MenuKey('q')
	.set STATE_LENGTH, 10
	.set RECORD_SIZE, R_STATES + 3 * STATE_LENGTH
	.set RECORD_MAGIC, 0x4D424831
	.set MENU_ID, 128
	.set BAR_POINT, (5 << 16) + 300

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

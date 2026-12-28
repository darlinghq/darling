| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the lmq1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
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
	.set _InitCursor, 0xA850
	.set _NewWindow, 0xA913
	.set CurStackBase, 0x908

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. Below A5: the QuickDraw globals InitGraf fills (130 bytes, ending with thePort at -4(A5)), then the application's.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_WINDOW, -180		| long: the window
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 602			| not a multiple of 4: A5 minus CurStackBase must still be this
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file LMQ1.result.
	.set R_MAGIC, 0			| 'LMQ1'
	.set R_VBL_HEAD, 4		| long: qHead of VBLQueue (0x162)
	.set R_VBL_TAIL, 8		| long: qTail of VBLQueue (0x166)
	.set R_EVT_HEAD, 12		| long: qHead of EventQueue (0x14C)
	.set R_DRV_HEAD, 16		| long: qHead of DrvQHdr (0x30A)
	.set R_VEC0, 20			| long: the long at address 0: the address of the spare block
	.set R_VEC1, 24			| long: the long at address 4 (0)
	.set R_SPARE, 28		| long: the first long of the block at the start (0)
	.set R_WALK, 32			| long: the links followed when the empty event queue head is read as an element, up to a zero link (2)
	.set R_LONG, 36			| long: what a long written through *(long *)0 reads back as
	.set R_BYTE, 40			| long: what a byte written through it reads back as
	.set R_VECTORS, 44		| long: 0 if the vectors at $8 to $FF are as before the writes through NIL
	.set R_HEADS, 48		| long: the change of the VBL queue head ORed with the event queue head, after the writes (0)
	.set R_OWN, 52			| long: the long at address 0 after the program wrote its own value and made a trap
	.set RECORD_SIZE, 64
	.set G_VECTORS, -600		| long: the sum of the vectors before the writes
	.set NIL_BYTES, 0x10000		| written through *(long *)0
	.set OWN_VALUE, 0x50FFC001	| the value a debugger keeps at address 0 (Technical Note OV15)
	.set _TickCount, 0xA975
	.set RECORD_MAGIC, 0x4C4D5131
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

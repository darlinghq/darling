| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the rsrchook1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Read, 0xA002
	.set _Close, 0xA001
	.set _GetResource, 0xA9A0
	.set _LoadResource, 0xA9A2
	.set _SetResLoad, 0xA99B
	.set _ReallocateHandle, 0xA027
	.set _GetOSTrapAddress, 0xA346
	.set _SetOSTrapAddress, 0xA247

| The jump table: A5 offset of the table (CODE 0 header), two 8-byte entries (main in segment 1, the routine in segment 2).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 16
| The A5 world.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_CALLS, -184		| long: how many times the hook ran
	.set G_OLD, -188		| long: the routine that was in the $A0FC vector before the hook
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 576
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file RSRCHOOK1.result.
	.set R_MAGIC, 0			| 'RHK2'
	.set R_CALLS, 4			| long: the number of calls of the hook in all
	.set R_B128, 8			| byte: the first byte of 'TEST' 128 (0x5A: the hook called the default routine, which loads it, and changed it in place)
	.set R_B130, 9			| byte: the first byte of 'TEST' 130 (0x43: the hook chained to the default routine, which loads it)
	.set R_ATTR, 10			| byte: the attribute byte of the reference of 'TEST' 129, as the hook saw it at offset 4
	.set R_NOLOAD_EMPTY, 11		| byte: 1 if the handle of 'TEST' 131 got with ResLoad off had no block
	.set R_RAW, 12			| 4 bytes: what the hook read from 'TEST' 129 through the reference number of the map
	.set R_UNPACKED, 16		| 4 bytes: 'TEST' 129 as the program got it (the hook gave the empty handle a block and wrote it)
	.set R_DATAOFF, 20		| long: the first long of the map the hook saw (the offset of the resource data in the file)
	.set R_ID, 24			| word: the ID in the reference of 'TEST' 129, as the hook saw it
	.set R_NOLOAD_CALLS, 26		| word: how many times the hook ran for the look-up with ResLoad off (0)
	.set R_LOAD_CALLS, 28		| word: how many times it ran for LoadResource of that empty handle (1)
	.set R_LOAD_B, 30		| byte: the first byte of 'TEST' 131 after LoadResource (0x44)
	.set R_SEG, 32			| long: what the routine of the packed segment 2 gave ('SEG2'), 0 if it is not called
	.set R_PICT, 36			| 8 bytes: the picFrame of the packed 'PICT' 202, as GetPicture gave it
	.set R_ICON, 44			| 4 bytes: the start of the packed 'ICON' 201, from GetIcon
	.set R_CICN, 48			| 8 bytes: the bounds of the icon that GetCIcon made of the packed 'cicn' 203
	.set R_MENU, 56			| word: the number of items of the menu that GetMenu made of the packed 'MENU' 201
	.set R_TOOL_CALLS, 58		| word: how many times the hook ran for these and for the dialog
	.set R_DBOX, 60			| 8 bytes: the rectangle of the item of the dialog of the packed 'DLOG' and 'DITL' 204
	.set R_RELEASED, 68		| long: what GetPicture gave when the routine released 'PICT' 205 (0)
	.set R_RELEASED_ERR, 72		| word: ResError after it (-192)
	.set R_CLOSED_ERR, 74		| word: ResError after GetPicture of 'PICT' 206, whose routine closes its file (-192)
	.set R_CLOSED, 76		| long: what it gave (0)
	.set RECORD_SIZE, 80
	.set _ResError, 0xA9AF
	.set _CloseResFile, 0xA99A
	.set CURAPREFNUM, 0x900
	.set G_DTYPE, -340		| word: GetDItem's type
	.set G_DITEM, -344		| long: GetDItem's handle
	.set G_DBOX, -352		| 8 bytes: GetDItem's rectangle
	.set G_THEPORT, -356		| thePort, with the other QuickDraw globals below it
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _InitDialogs, 0xA97B
	.set _GetIcon, 0xA9BB
	.set _GetPicture, 0xA9BC
	.set _GetCIcon, 0xAA1E
	.set _GetMenu, 0xA9BF
	.set _CountMItems, 0xA950
	.set _GetNewDialog, 0xA97C
	.set _GetDItem, 0xA98D
	.set _ReleaseResource, 0xA9A3
	.set _TickCount, 0xA975
	.set _VInstall, 0xA033
	.set _VRemove, 0xA034
	.set CURMAP, 0xA5A
	.set G_VBL, -372		| the VBL task record, 14 bytes
	.set STRESS_TICKS, 180
	.set RECORD_MAGIC, 0x52484B32
	.set PB_SIZE, 128
	.set FRAME, -(PB_SIZE + 8)	| the locals of a routine that makes a parameter block and a buffer of 8 bytes below its A6
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_REFNUM, 24
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Device Manager fixture devmgr3 (our own source, GNU as syntax for m68k-elf). the traps are Operating System traps
| (Inside Macintosh: Devices) and the generated words; the others are the generated trap words of tools/classic-gen (Multiversal, MIT).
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
	.set _PBControlSync, 0xA004
	.set _PBStatusSync, 0xA005
	.set _PBKillIOSync, 0xA006
	.set _PBControlAsync, 0xA404
	.set _PBKillIOAsync, 0xA406

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -200		| the result record, RECORD_SIZE bytes (the QuickDraw globals fill -130 to -4)
	.set G_PB, -340			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 344
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file DEVMGR3.result: 'DEV3', a word counting the words that follow, then one word per
| check, in the order of the checks (check_result.py names them).
	.set R_MAGIC, 0
	.set R_COUNT, 4
	.set R_WORDS, 6
	.set RECORD_SIZE, 6 + 2 * 28
	.set RECORD_MAGIC, 0x44455633

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_CSCODE, 26
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48
	.set _PBOpenSync, 0xA000
	.set _PBCloseSync, 0xA001
	.set _NewHandle, 0xA122
	.set _NewPtr, 0xA11E
	.set _BlockMove, 0xA02E
	.set _HLock, 0xA029
	.set _DrvrInstall, 0xA03D
	.set _DrvrInstallReserveMem, 0xA43D
	.set _DrvrRemove, 0xA03E
	.set UTABLE_BASE, 0x11C
	.set DCTL_DRIVER, 0
	.set DCTL_FLAGS, 4
	.set DCTL_REFNUM, 24
	.set IO_CSPARAM, 28

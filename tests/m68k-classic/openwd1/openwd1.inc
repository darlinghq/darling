| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the working directory fixture openwd1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _HGetFInfo, 0xA20C
	.set _GetFInfo, 0xA00C
	.set _GetVol, 0xA014
	.set _HFSDispatch, 0xA260
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B

| HFSDispatch selectors (Inside Macintosh: Files, "File Manager Reference")
	.set SEL_OPENWD, 1
	.set SEL_DIRCREATE, 6
	.set SEL_GETWDINFO, 7

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world. The QuickDraw globals end with thePort at -4(A5) and begin at -130.
	.set G_QD_THEPORT, -4
	.set G_PB, -300			| an HFS parameter block, 128 bytes
	.set G_RECORD, -360		| the result record, RECORD_SIZE bytes
	.set BELOW_A5, 380
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file OPENWD1.result.
	.set R_MAGIC, 0			| 'OWD1'
	.set R_STAGE, 4			| word: the number of the last step that was reached
	.set R_VREF, 6			| word: the reference number GetVol gave for the default directory
	.set R_WDINFO_ERR, 8		| word: PBGetWDInfo on it
	.set R_VOL, 10			| word: the volume reference number it gave (ioWDVRefNum)
	.set R_BASE, 12			| long: the directory ID it gave (ioWDDirID), the application's folder
	.set R_DIRCREATE_ERR, 16	| word: PBDirCreate of the folder OWD1SUB in it (a folder that is there already is not an error)
	.set R_SUB, 18			| long: the new folder's directory ID
	.set R_CREATE_ERR, 22		| word: PBHCreate of the file OWD1FILE in the new folder
	.set R_OPENWD_ERR, 24		| word: PBOpenWD(ioNamePtr = OWD1SUB, ioVRefNum = the volume, ioWDDirID = the application's folder)
	.set R_WD, 26			| word: the working directory reference number it gave
	.set R_INFO_ERR, 28		| word: PBGetWDInfo on that working directory
	.set R_WDDIR, 30		| long: the directory ID it names (must be the new folder's)
	.set R_FINFO_ERR, 34		| word: PBGetFInfo (old style) of OWD1FILE by the working directory reference number
	.set R_NOFOLDER_ERR, 36		| word: PBOpenWD with the name of a folder that is not there (must fail)
	.set R_FILENAME_ERR, 38		| word: PBOpenWD with the name of the file (not a folder; must fail)
	.set R_PARTIAL_ERR, 40		| word: PBOpenWD with the partial pathname ':OWD1SUB' relative to the application's folder
	.set R_PARTIAL_WD, 42		| word: its working directory reference number
	.set R_PARTIAL_DIR, 44		| long: the directory ID it names (the new folder's)
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x4F574431

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_WDINDEX, 26
	.set IO_PERMSSN, 27
	.set IO_WDPROCID, 28
	.set IO_BUFFER, 32
	.set IO_WDVREFNUM, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_DIRID, 48
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

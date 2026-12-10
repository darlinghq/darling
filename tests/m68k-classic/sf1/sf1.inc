| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Standard File fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91) and "The Standard
| File Package" (the selector word on top of the stack for _Pack3).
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
	.set _Pack3, 0xA9EA
	.set _GetDItem, 0xA98D
	.set _GetIText, 0xA990

	.set SEL_SFPUTFILE, 1
	.set SEL_SFGETFILE, 2
	.set SEL_STDPUT, 5
	.set SEL_STDGET, 6

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -1300		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_STD, -500		| a StandardFileReply, 88 bytes
	.set G_SFR, -600		| an SFReply, 74 bytes
	.set G_TYPES, -620		| an SFTypeList, 16 bytes
	.set G_PB, -760			| an HFS parameter block, 128 bytes
	.set G_FCALLS, -764		| word: how many times the file filter ran
	.set G_FSEEN, -766		| word: bit 0 set when the filter saw a name that starts with "a", bit 1 "h", bit 2 "b"
	.set G_FSIZE, -770		| long: ioFlLgLen of the file "alpha.txt"
	.set G_FATTR, -772		| word: the OR of the ioFlAttrib bytes the filter saw
	.set G_FVREF, -774		| word: the ioVRefNum the filter saw last
	.set G_HOOK, -776		| word: bit 0 set by the hook's first call (-1), bit 1 by its last call (-2), bit 2 by any other item
	.set G_HITEM, -782		| long: the item handle the second hook got from GetDItem
	.set G_HTYPE, -778		| word: its item type
	.set G_HBOX, -790		| the item rectangle, 8 bytes
	.set G_HNAME, -1046		| the text of the name item the second hook read, a Pascal string (256 bytes)
	.set G_HOOK2, -1048		| word: bit 0 set by the second hook's first call, bit 1 by its last call, bit 2 by the Save item, bit 3 when it read the name
	.set BELOW_A5, 1304
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SF1.result.
	.set R_MAGIC, 0			| 'SFP1'
	.set R_STEP, 4			| word: the dialog the application is about to show (1 to 5), 6 at the end
	.set R_PUT_GOOD, 6		| StandardPutFile: sfGood
	.set R_PUT_REPL, 8		| sfReplacing
	.set R_PUT_NAME, 10		| sfFile.name, a Pascal string in 32 bytes
	.set R_PUT_VREF, 42		| sfFile.vRefNum
	.set R_PUT_PARID, 44		| sfFile.parID (long)
	.set R_GET_GOOD, 48		| StandardGetFile: sfGood
	.set R_GET_TYPE, 50		| sfType (long)
	.set R_GET_NAME, 54		| sfFile.name, 32 bytes
	.set R_GET_ISFOLDER, 86		| sfIsFolder
	.set R_FCALLS, 88		| the file filter's calls
	.set R_FSEEN, 90		| the names it saw
	.set R_FSIZE, 92		| ioFlLgLen of alpha.txt (long)
	.set R_FATTR, 96		| the OR of ioFlAttrib
	.set R_FVREF, 98		| the ioVRefNum the filter saw
	.set R_GET_VREF, 100		| sfFile.vRefNum
	.set R_SF_GOOD, 102		| SFGetFile: good (the user cancelled)
	.set R_HOOK, 104		| the hook's calls of SFGetFile
	.set R_SFP_GOOD, 106		| SFPutFile: good
	.set R_SFP_NAME, 108		| fName, 32 bytes
	.set R_SFP_VREF, 140		| vRefNum
	.set R_SFP_VERS, 142		| version
	.set R_CURDIR, 144		| CurDirStore (long) after the last dialog
	.set R_SFDISK, 148		| SFSaveDisk (word)
	.set R_PUT_PARID_EQ, 150	| word: 1 when SFPutFile's vRefNum is not 0
	.set R_GET_PARID, 152		| sfFile.parID of the file StandardGetFile chose (long)
	.set R_HOOK2, 160		| the second hook (SFPutFile): its calls
	.set R_HNAME, 162		| the name it read from the name item, 32 bytes
	.set R_SFP2_GOOD, 194		| SFPutFile with the second hook: good
	.set R_SFP2_NAME, 196		| fName, 32 bytes
	.set RECORD_SIZE, 228
	.set RECORD_MAGIC, 0x53465031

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

	.set CI_VREF, 22
	.set CI_ATTRIB, 30
	.set CI_LGLEN, 54

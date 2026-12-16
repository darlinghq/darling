| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the volumes fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HFSDispatch, 0xA260
	.set _HGetVInfo, 0xA207
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Read, 0xA002
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
	.set BELOW_A5, 520

	.set G_RECORD, -100
	.set G_NAME, -360
	.set G_PB, -500

	.set PB_SIZE, 128
| The result record, big-endian, in the file VOLS1.result.
	.set R_MAGIC, 0			| 'VOL1'
	.set R_NVOLS, 4			| word: how many volumes PBHGetVInfo lists by index
	.set R_FOUND, 6			| word: the index of the volume named ClassicFixture (0: not listed)
	.set R_VREF, 8			| word: its ioVRefNum
	.set R_ATRB, 10			| word: its ioVAtrb
	.set R_SIG, 12			| word: its ioVSigWord
	.set R_ROOT_ERR, 14		| word: PBGetCatInfo of its root directory (dirID 2, index -1)
	.set R_ROOT_ID, 16		| long: ioDrDirID
	.set R_ROOT_PAR, 20		| long: ioDrParID
	.set R_ROOT_NAME, 24		| the name, a Pascal string in 20 bytes
	.set R_PAR_ERR, 44		| word: PBGetCatInfo of dirID 1 (the parent of the root) with the volume's number, index -1
	.set R_NAME_ERR, 46		| word: PBGetCatInfo of "ClassicFixture:Nested:Cafe" (volume 0, dirID 0)
	.set R_NAME_VREF, 48		| word: the ioVRefNum it answers
	.set R_OPEN_ERR, 50		| word: HOpen of ":Nested:Cafe" on the volume (vRefNum, dirID 2)
	.set R_READ_ERR, 52		| word: Read
	.set R_READ_N, 54		| long: bytes read
	.set R_DATA, 58			| the bytes read, 16
	.set RECORD_SIZE, 76
	.set RECORD_MAGIC, 0x564F4C31

	.set IO_NAMEPTR, 18
	.set IO_VREFNUM, 22
	.set IO_REFNUM, 24
	.set IO_DIRINDEX, 28
	.set IO_VOLINDEX, 28
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_ACTCOUNT, 40
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set IO_VATRB, 38
	.set IO_VSIG, 64
	.set IO_DIRID, 48
	.set IO_DRPARID, 100
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

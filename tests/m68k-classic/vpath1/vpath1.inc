| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the volume path fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HFSDispatch, 0xA260
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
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
| The result record, big-endian, in the file VPATH1.result.
	.set R_MAGIC, 0			| 'VPT1'
	.set R_ROOT_ERR, 4		| word: PBGetCatInfo of ":usr:" (volume -100, dirID 0, index 0)
	.set R_ROOT_ID, 6		| long: ioDrDirID
	.set R_ROOT_PAR, 10		| long: ioDrParID
	.set R_FILE_ERR, 14		| word: the same call for ":usr:bin:true"
	.set R_DEF_ERR, 16		| word: the same call for ":vpath1", which is in the default directory
	.set R_NONE_ERR, 18		| word: the same call for ":usr:vpath1none", which is nowhere
	.set RECORD_SIZE, 20
	.set RECORD_MAGIC, 0x56505431
	.set BOOT_VREF, -100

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

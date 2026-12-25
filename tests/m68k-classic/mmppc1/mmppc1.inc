| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the 68k-to-PowerPC Mixed Mode fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" and Inside Macintosh: PowerPC
| System Software (Mixed Mode Manager, Code Fragment Manager); gen_pef.py reads the DATA_OFFSET, PPC_* and procInfo values from here.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _HighLevelFSDispatch, 0xAA52	| D0 = 1: FSMakeFSSpec
	.set _CodeFragmentDispatch, 0xAA5A	| selector word on the stack: 2 GetDiskFragment, 4 CloseConnection, 5 FindSymbol
	.set _MixedModeDispatch, 0xAA59		| D0.W = 0: NewRoutineDescriptor, 1: DisposeRoutineDescriptor

	.set DATA_OFFSET, 64		| where the PowerPC container starts in the application's data fork (the bytes before it are not a
					| PEF header); in the 24 mode (OTHER_FILE) the container is mmppc1.lib, from offset 0
	.set K_LOAD_CFRAG, 1		| kReferenceCFrag (kLoadCFrag)
	.set K_POWERPC_ISA, 1		| kPowerPCISA
	.set K_TVECTOR_CLASS, 2		| kTVectorCFragSymbol
	.set K_TOC_CLASS, 3		| kTOCCFragSymbol

| procInfo values (Mixed Mode Manager, Figure 2-6): the convention in bits 0-3, the result size code at bit 4, 2 bits per parameter from bit 6
	.set PI_COMBINE_PASCAL, 0x2F0	| pascal long Combine(long a, short b)
	.set PI_COMBINE_C, 0x2F1	| the same with the C convention
	.set PI_BUMP, 0x001		| void Bump(void), C: no parameter, no result
	.set PI_COUNT_PASCAL, 0x030	| pascal long GetCount(void)
	.set PI_COUNT16_PASCAL, 0x020	| pascal short GetCount(void): the low 16 bits of the routine's result

| The PowerPC fragment (gen_pef.py): Combine(a, b) = a * 16 + b; Bump adds 1 to a long of its data section, GetCount returns it; the long is
| exported as MMCounter, a direct data area (TOC) symbol
	.set PPC_COUNT_START, 0x00010064
	.set COMBINE_A, 0x1234
	.set COMBINE_B, 5
	.set COMBINE_C_A, 0xABC
	.set COMBINE_C_B, 7
	.set BUMPS, 3

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64		| the result record, RECORD_SIZE bytes
	.set G_SPEC, -140		| an FSSpec, 70 bytes
	.set G_ERRNAME, -208		| errName, a Str63 (64 bytes)
	.set G_CID, -212		| the connection ID
	.set G_MAIN, -216		| mainAddr
	.set G_SYM, -220		| FindSymbol's address output
	.set G_CLASS, -222		| FindSymbol's class output (a byte)
	.set G_TV_COMBINE, -228		| the three transition vectors
	.set G_TV_BUMP, -232
	.set G_TV_COUNT, -236
	.set G_UPP_CP, -240		| the descriptors: Combine Pascal, Combine C, Bump, GetCount long, GetCount short
	.set G_UPP_CC, -244
	.set G_UPP_BUMP, -248
	.set G_UPP_COUNT, -252
	.set G_UPP_COUNT16, -256
	.set G_COUNTER, -260		| MMCounter's address
	.set G_PB, -384			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 384
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MMPPC1.result
	.set R_MAGIC, 0			| 'MMP1'
	.set R_STAGE, 4			| word: the last step reached
	.set R_SPEC_ERR, 6		| word: FSMakeFSSpec's result
	.set R_LOAD_ERR, 8		| word: GetDiskFragment's result
	.set R_FIND_ERR, 10		| word: the results of the three FindSymbol calls, or-ed
	.set R_CLASS, 12		| word: the symbol class of Combine
	.set R_CLOSE_ERR, 14		| word: CloseConnection's result
	.set R_CID, 16			| the connection ID
	.set R_TV, 20			| Combine's transition vector
	.set R_UPP_CP, 24		| the Pascal descriptor of Combine
	.set R_UPP_AGAIN, 28		| NewRoutineDescriptor with the same arguments again
	.set R_UPP_CC, 32		| the C descriptor of Combine
	.set R_PASCAL, 36		| Combine(COMBINE_A, COMBINE_B) through the Pascal descriptor
	.set R_C, 40			| Combine(COMBINE_C_A, COMBINE_C_B) through the C descriptor
	.set R_COUNT, 44		| GetCount after BUMPS calls of Bump, a long result
	.set R_COUNT16, 48		| word: the same through a descriptor with a 2-byte result
	.set R_DESC_ISA, 50		| word: the ISA byte of the Pascal descriptor's record (offset 17)
	.set R_COUNTER, 52		| the long at MMCounter after the calls
	.set R_TOC_CLASS, 56		| word: MMCounter's symbol class
	.set RECORD_SIZE, 60
	.set RECORD_MAGIC, 0x4D4D5031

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

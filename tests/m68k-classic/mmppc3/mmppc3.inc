| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the PowerPC routines and clock fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
| tools/classic-gen (Multiversal, MIT); frames follow Inside Macintosh volume I "Using Assembly Language" and Inside Macintosh: PowerPC
| System Software (Mixed Mode Manager, Code Fragment Manager); gen_pef.py reads the DATA_OFFSET, procInfo and other values from here.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _HighLevelFSDispatch, 0xAA52	| D0 = 1: FSMakeFSSpec
	.set _CodeFragmentDispatch, 0xAA5A	| selector word on the stack: 2 GetDiskFragment, 4 CloseConnection, 5 FindSymbol
	.set _MixedModeDispatch, 0xAA59		| D0.W = 0: NewRoutineDescriptor

	.set DATA_OFFSET, 64		| where the PowerPC container starts in the application's data fork
	.set K_LOAD_CFRAG, 1		| kReferenceCFrag (kLoadCFrag)
	.set K_M68K_ISA, 0		| kM68kISA
	.set K_POWERPC_ISA, 1		| kPowerPCISA
	.set MIXED_MODE_MAGIC, 0xAAFE	| the first word of a routine descriptor

| procInfo values (Mixed Mode Manager, Figure 2-6): the convention in bits 0-3 (1: C), the result size code at bit 4, 2 bits per parameter from
| bit 6 (3: four bytes)
	.set PI_C_LONG_LONG, 0x0F1	| long f(long), C: the 68k callback, LowMem and MakeDesc
	.set PI_C_LONG_LONG2, 0x3F1
	.set PI_C_LONG, 0x031		| long f(void), C
	.set PI_C_VOID, 0x001		| void f(void), C
	.set PI_C_VOID_LONG, 0x0C1	| void f(long), C	| long f(long, long), C: CallBack

| The PowerPC fragment: gen_pef.py
	.set TICKS, 0x16A
	.set TRIPLE_X, 14
	.set TICKS_SET, 1000000
	.set FIRE_WAIT, 600		| ticks to wait for the two Time Manager tasks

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
	.set G_UPP_MAKEDESC, -228	| the descriptors of the PowerPC routines
	.set G_UPP_CALLDESC, -232
	.set G_UPP_ARM, -236
	.set G_UPP_FIRED, -240
	.set G_UPP_SETTICKS, -244
	.set G_DESC, -248		| PowerPC code's descriptor of Triple
	.set G_DEADLINE, -252
	.set G_PB, -384			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 384
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MMPPC3.result
	.set R_MAGIC, 0			| 'MMP3'
	.set R_STAGE, 4			| word: the last step reached
	.set R_LOAD_ERR, 6		| word: GetDiskFragment's result
	.set R_FIND_ERR, 8		| word: the results of the FindSymbol calls, or-ed
	.set R_CLOSE_ERR, 10		| word: CloseConnection's result
	.set R_DESC, 12			| NewRoutineDescriptor(kPowerPCISA) of Triple, made by PowerPC code
	.set R_DESC_WORD, 16		| word: its first word
	.set R_JSR, 20			| a JSR to it with TRIPLE_X, from 68k code
	.set R_CALLDESC, 24		| CallDesc(it, TRIPLE_X)
	.set R_FIRED, 28		| Fired() when both tasks had run or the wait ended
	.set R_TICKS, 32		| Ticks as 68k code read it after SetTicks(TICKS_SET)
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x4D4D5033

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

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the PowerPC-to-68k Mixed Mode fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of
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
	.set PI_C_LONG_LONG2, 0x3F1	| long f(long, long), C: CallBack

| The PowerPC fragment (gen_pef.py):
|   LowMem(x): stores x in ApplScratch (0x0A78) and returns CurrentA5 (0x0904), with loads and stores at those addresses
|   CallBack(proc, x): returns CallUniversalProc(proc, PI_C_LONG_LONG, x), imported from InterfaceLib
|   MakeDesc(proc): returns NewRoutineDescriptor(proc, PI_C_LONG_LONG, kM68kISA), imported from InterfaceLib
| The 68k callback: returns x * 2 + 1 and counts its calls in an A5 global
	.set APPL_SCRATCH, 0x0A78
	.set CURRENT_A5, 0x0904
	.set SCRATCH_VALUE, 0x5A17C0DE
	.set CB_X1, 0x100
	.set CB_X2, 0x2345
	.set CB_X3, 0x777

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
	.set G_UPP_LOWMEM, -228		| the descriptors of the PowerPC routines
	.set G_UPP_CALLBACK, -232
	.set G_UPP_MAKEDESC, -236
	.set G_UPP_68K, -240		| the descriptor of the 68k callback that 68k code made
	.set G_CBCOUNT, -244		| the calls of the 68k callback
	.set G_PB, -384			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 384
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file MMPPC2.result
	.set R_MAGIC, 0			| 'MMP2'
	.set R_STAGE, 4			| word: the last step reached
	.set R_LOAD_ERR, 6		| word: GetDiskFragment's result
	.set R_FIND_ERR, 8		| word: the results of the three FindSymbol calls, or-ed
	.set R_CLOSE_ERR, 10		| word: CloseConnection's result
	.set R_A5, 12			| the program's A5
	.set R_A5_SEEN, 16		| CurrentA5 as the PowerPC code read it
	.set R_SCRATCH, 20		| ApplScratch's first long after the PowerPC code stored to it
	.set R_CB_BARE, 24		| CallBack(the callback's address, CB_X1)
	.set R_CB_DESC, 28		| CallBack(68k code's descriptor of the callback, CB_X2)
	.set R_UPP_68K, 32		| that descriptor
	.set R_UPP_PPC, 36		| MakeDesc(the callback): PowerPC code's descriptor of it
	.set R_UPP_PPC_WORD, 40		| word: its first word
	.set R_JSR, 44			| a JSR to PowerPC code's descriptor with CB_X3, from 68k code
	.set R_CBCOUNT, 48		| the calls of the callback
	.set RECORD_SIZE, 52
	.set RECORD_MAGIC, 0x4D4D5032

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

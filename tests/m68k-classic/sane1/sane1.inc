| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the SANE fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the opwords are those of Apple Numerics Manual (2nd ed.), Appendix E.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _FP68K, 0xA9EB
	.set _Elems68K, 0xA9EC
	.set _DecStr68K, 0xA9EE
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -64		| the result record, RECORD_SIZE bytes
	.set G_PB, -192			| an HFS parameter block, 128 bytes
	.set G_A, -208			| an extended number
	.set G_B, -224			| an extended number
	.set G_DEC, -256		| a decimal record
	.set G_FORM, -260		| a decform record
	.set G_HV, -264			| long: the halt vector
	.set G_ENVW, -266		| word: an environment word
	.set BELOW_A5, 288
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SANE1.result.
	.set R_MAGIC, 0			| 'SAN1'
	.set R_SGL, 4			| long: 1/3 converted to single (FX2S)
	.set R_INT, 8			| word: 2.5 converted to integer (FX2I)
	.set R_ENV1, 10			| word: the environment word after those two
	.set R_DBL, 12			| 8 bytes: the decimal record 314e-2 converted to extended and then to double (FDEC2X, FX2D)
	.set R_CLASS, 20		| word: FCLASSX of +Inf
	.set R_HALTS, 22		| word: how many times the halt handler ran
	.set R_EXP2, 24			| 8 bytes: Elems68K exp2(3) converted to double
	.set R_STR, 32			| 12 bytes: FDEC2STR of 314e-2 (floating style, 5 digits), a Pascal string
	.set R_ENV2, 44			| word: the environment word after the halted division
	.set R_HALT_RES, 46		| word: the sign and exponent of the halted division's result
	.set RECORD_SIZE, 48
	.set RECORD_MAGIC, 0x53414E31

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

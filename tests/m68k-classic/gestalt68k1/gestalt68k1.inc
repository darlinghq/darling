| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the gestalt68k1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT): _NewGestalt and _ReplaceGestalt are the trap number of _Gestalt with bits 9 and 10.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Gestalt, 0xA1AD
	.set _NewGestalt, 0xA3AD
	.set _ReplaceGestalt, 0xA5AD
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_RECORD, -320
	.set G_SEEN, -100		| long: the selector the function was entered with
	.set G_PB, -240
	.set BELOW_A5, 400
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, in the file GESTALT68K1.result.
	.set R_MAGIC, 0			| 'GST1'
	.set R_E_NEW, 4			| word: NewGestalt('tsta', function 1)
	.set R_E_GET, 6			| word: Gestalt('tsta')
	.set R_RESPONSE, 8		| long: its response (0x00ABCDEF, from A0 of the function)
	.set R_SEEN, 12			| long: the selector in D0 when the function ran ('tsta')
	.set R_E_DUP, 16		| word: NewGestalt('tsta') again
	.set R_E_REPLACE, 18		| word: ReplaceGestalt('tsta', function 2)
	.set R_OLD, 20			| long: the old function's address ReplaceGestalt gave in A0
	.set R_FUNC1, 24		| long: the address of function 1
	.set R_RESPONSE2, 28		| long: Gestalt('tsta') after the replacement (0x22222222)
	.set R_E_UNDEF_REPL, 32		| word: ReplaceGestalt of a selector nobody answers
	.set R_E_UNDEF_GET, 34		| word: Gestalt of a selector nobody answers
	.set R_E_SYSV, 36		| word: ReplaceGestalt('sysv', function 3)
	.set R_SYSV_RESP, 40		| long: Gestalt('sysv') after it (0x00000999)
	.set R_E_DUP_SYSV, 44		| word: NewGestalt('sysv', ...), a selector the System answers
	.set R_E_VERS, 48		| word: Gestalt('vers'), the version of the Gestalt Manager
	.set R_VERS_RESP, 52		| long: its response (the low-order word is 1)
	.set R_KEPT_D1, 56		| long: D1, D2 and A1 after the Gestalt that ran function 1
	.set R_KEPT_D2, 60
	.set R_KEPT_A1, 64
	.set R_E_FUNC, 68		| word: Gestalt of a selector whose function returns dupFNErr
	.set R_FUNC_RESP, 72		| long: its response, which is 0 on an error
	.set RECORD_SIZE, 76
	.set RECORD_MAGIC, 0x47535431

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

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the scriptutil1 fixture (our own source, GNU as syntax for m68k-elf). The trap words and the low-memory addresses are those of Inside
| Macintosh: Inside Macintosh: Text (Script Manager) and the universal interfaces; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _ScriptUtil, 0xA8B5
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 448
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written to the file SCRIPTUTIL1.result: the magic, then what each ScriptUtil call answered (selectors on the stack, Inside Macintosh: Text, Script Manager).
	.set R_MAGIC, 0			| SUT1
	.set R_SET, 4			| word: SetScriptManagerVariable(smFontForce = 8, 5)
	.set R_GET, 6			| long: GetScriptManagerVariable(8)
	.set R_FONT, 10			| word: FontScript
	.set R_INTL, 12			| word: IntlScript
	.set R_CTYPE, 14		| word: CharType(buffer holding 'A', 0)
	.set R_SETSV, 16		| word: SetScriptVariable(0, 4, 5)
	.set R_BADVERB, 18		| word: SetScriptManagerVariable(1, 5), an odd verb
	.set R_CACHE, 20		| word: InitDateCache
	.set R_YEAR, 22			| word: the year of LongSecondsToDate(0)
	.set R_DOW, 24			| word: the day of the week of LongSecondsToDate(0)
	.set R_SDSTAT, 26		| word: StringToDate("12/22/2026"), its status
	.set R_SDUSED, 28		| word: the length it used
	.set R_SDYEAR, 30		| word: the year of its date record
	.set R_SDMONTH, 32		| word: the month
	.set R_SDDAY, 34		| word: the day
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x53555431
	.set G_TMP, -112		| scratch: the date record (28 bytes) at -112, the seconds (8 bytes) at -84, a text byte at -76, the cache (512 bytes) is below the page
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

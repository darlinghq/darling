| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the TEDispatch fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the selectors of _TEDispatch (a word on top of the stack) and the frames follow Inside Macintosh: Text, TextEdit.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _OpenPort, 0xA86F
	.set _SetPortBits, 0xA875
	.set _NewHandleClear, 0xA322
	.set _TENew, 0xA9D2
	.set _TEStyleNew, 0xA83E
	.set _TEDispose, 0xA9CD
	.set _TESetText, 0xA9CF
	.set _TESetSelect, 0xA9D1
	.set _TECopy, 0xA9D5
	.set _TEDispatch, 0xA83D

	.set SEL_STYLEPASTE, 0
	.set SEL_GETSTYLEHANDLE, 4
	.set SEL_SETSTYLEHANDLE, 5
	.set SEL_GETSTYLESCRAPHANDLE, 6
	.set SEL_USESTYLESCRAP, 11
	.set SEL_CUSTOMHOOK, 12
	.set SEL_NUMSTYLES, 13
	.set SEL_FEATUREFLAG, 14

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_PORT, -416		| a GrafPort, 108 bytes
	.set G_BITS, -432		| a BitMap, 14 bytes
	.set G_BUF, -688		| the application's own 1-bit image: 64 pixels (8 bytes) a row, 32 rows
	.set G_TE1, -692		| the styled TEHandle
	.set G_TE2, -696		| a second TEHandle
	.set G_SCRAP, -700		| the style scrap
	.set G_HOOK, -704		| the variable that TECustomHook swaps
	.set G_STY, -708		| the style handle
	.set BELOW_A5, 712
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

	.set BUF_ROWBYTES, 8
	.set BUF_ROWS, 32

	.set TE_LENGTH, 60

| The result record, written big-endian to the file TED1.result.
	.set R_MAGIC, 0			| 'TED1'
	.set R_FLAGS, 4			| word: bit 0 TEGetStyleHandle of a TEStyleNew record is not NIL, 1 it is NIL for a TENew record,
					| 2 TEGetStyleScrapHandle is NIL for a TENew record, 3 the style scrap of a selection is not NIL
	.set R_NRUNS0, 6		| word: nRuns of the style record of the new styled record
	.set R_SCRAPN, 8		| word: scrpNStyles of the style scrap of the selection (0, 5)
	.set R_NUMSTYLES, 10		| word: TENumStyles(0, 11) after TEUseStyleScrap with two styles
	.set R_NRUNS1, 12		| word: nRuns after it
	.set R_RUN1START, 14		| word: startChar of the second run
	.set R_NUMSTYLES2, 16		| word: TENumStyles(0, 11) of a second record after TESetStyleHandle with that style record
	.set R_FEAT0, 18		| word: the first TEFeatureFlag(teFAutoScroll, teBitSet) result
	.set R_HOOK0, 20		| long: *addr after the first TECustomHook(intDrawHook)
	.set R_HOOK1, 24		| long: *addr after the second
	.set R_TELEN, 28		| word: teLength after TEStylePaste of a copy of five characters at the end of eleven
	.set R_FEAT1, 30		| word: the second TEFeatureFlag result
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x54454431

	.set PB_SIZE, 128
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the nm1 fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen (Multiversal, MIT: NotifyMgr.yaml
| NMInstall 0xA05E, NMRemove 0xA05F; ToolboxEvent.yaml GetNextEvent 0xA970, TickCount 0xA975); the NMRec is NotifyMgr.yaml:2-28 (36 bytes: qType 4, nmStr 24, nmResp 28,
| nmRefCon 32) and Inside Macintosh: Processes 5-105 to 5-119; frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _TickCount, 0xA975
	.set CurrentA5, 0x904
	.set _NMInstall, 0xA05E
	.set _NMRemove, 0xA05F
	.set _GetNextEvent, 0xA970

| The jump table: A5 offset of the table (CODE 0 header), one 8-byte entry (main, segment 1).
	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
| The A5 world. G_PB and G_RECORD are as in vbl1; the requests and counters are below them.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -328			| an HFS parameter block, 128 bytes
	.set G_NM1, -372		| 36 bytes each: the NMRecs (1: answered by the routine, installed twice; 2: nmResp -1; 3: qType 0)
	.set G_NM2, -408
	.set G_NM3, -444
	.set G_EVENT, -460		| 16 bytes: an EventRecord
	.set G_COUNT, -462		| word: runs of the response routine
	.set G_PARAM, -466		| long: the parameter the routine was given
	.set ZERO_FROM, -468
	.set ZERO_LONGS, 33		| clears -468 up to -336, the requests included
	.set BELOW_A5, 480
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file NM1.result.
	.set R_MAGIC, 0			| 'NM1 '
	.set R_INST1, 4			| word: NMInstall of request 1 (0)
	.set R_INST2, 6			| word: NMInstall of the same request again (0)
	.set R_FLAG, 8			| word: the runs of the routine when the polling loop ended (1)
	.set R_TICKS, 10		| word: the ticks the loop took (fewer than 100)
	.set R_COUNT, 12		| word: the runs of the routine 30 ticks later (1: one response)
	.set R_PARAM, 14		| word: 1 if the routine's parameter was request 1's address
	.set R_REMOVE, 16		| word: NMRemove of request 1 (0)
	.set R_QERR, 18			| word: NMRemove of request 2, after its notification removed it (qErr, -1)
	.set R_TYP1, 20			| word: NMInstall of request 3 (nmTypErr, -299)
	.set R_TYP2, 22			| word: NMRemove of request 3 (-299)
	.set R_INST3, 24		| word: NMInstall of request 2 (0)
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x4E4D3120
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

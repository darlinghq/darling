| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the aevent1 fixture (our own source, GNU as syntax for m68k-elf).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _Gestalt, 0xA1AD
	.set _TickCount, 0xA975
	.set _Button, 0xA974
	.set _Pack8, 0xA816
	.set _WaitNextEvent, 0xA860
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001

| Selectors of _Pack8 (Inside Macintosh: Interapplication Communication, the Apple Event Manager)
	.set SEL_INSTALL_HANDLER, 0x091F
	.set SEL_PROCESS_EVENT, 0x021B

	.set JT_OFFSET, 32
	.set JT_LENGTH, 8
	.set G_RECORD, -32
	.set G_EVENT, -48
	.set G_PB, -176
	.set BELOW_A5, 184
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH
| The result record, written big-endian to the file AEVENT1.result
	.set R_MAGIC, 0			| 'AEV1'
	.set R_GESTALT_ERR, 4		| word: _Gestalt('evnt')
	.set R_INSTALL_ERR, 6		| word: the two AEInstallEventHandler results, or'ed
	.set R_RESPONSE, 8		| long: its response
	.set R_CLASS, 12		| long: the event class of the high-level event
	.set R_ID, 16			| long: its event ID
	.set R_PROCESS_ERR, 20		| word: AEProcessAppleEvent
	.set R_CALLS, 22		| word: how often a handler ran
	.set R_EARLY, 24		| word: R_CALLS before the first event call
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x41455631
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
	.set HIGH_LEVEL_EVENT, 23

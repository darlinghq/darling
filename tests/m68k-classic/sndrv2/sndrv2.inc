| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Sound Driver fixture (our own source, GNU as syntax for m68k-elf). Trap words: the Device Manager's _Open, _Control,
| _Status, _Write and _KillIO (Inside Macintosh volume II, the Device Manager; the async bit is bit 10 of the word). The synthesizer records
| are those of Inside Macintosh volume II, the Sound Driver.
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Close, 0xA001
	.set _Open, 0xA000
	.set _Write, 0xA003
	.set _WriteAsync, 0xA403
	.set _InitGraf, 0xA86E
	.set _TickCount, 0xA975

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes
	.set G_PB, -420			| a parameter block, 128 bytes
	.set G_FT, -672			| the FTSynthRec (mode, pointer)
	.set G_FTSND, -736		| the FTSoundRec, 50 bytes
	.set G_WAVE, -1000		| a 256-byte wave table: a square wave
	.set G_FLAT, -1260		| a 256-byte wave table of silence
	.set BELOW_A5, 1264
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, the file SDV2.result (32 bytes of words).
	.set R_MAGIC, 0			| 'SDV2'
	.set R_STEP, 4			| word: the check that failed, 0 when all passed
	.set R_RUN, 6			| word: ioResult after 80 ticks (1: it plays)
	.set R_EDGES, 8			| 4 words: the changes of level in the main sound buffer, one for each note
	.set R_LAST, 16			| word: the ticks the sound went on after the last store into its duration
	.set R_RESULT, 18		| word: ioResult at its end
	.set R_LEFT, 20			| word: the duration in the record at its end
	.set R_AFTER, 22		| word: the changes of level in the buffer after the end
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x53445632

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

	.set RATE_880, 663413
	.set RATE_440, 331706
	.set RATE_660, 497560
	.set RATE_1320, 995119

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
	.set _Control, 0xA004
	.set _KillIO, 0xA006
	.set _Status, 0xA005
	.set _InitGraf, 0xA86E
	.set _TickCount, 0xA975

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes
	.set G_PB, -420			| a parameter block, 128 bytes
	.set G_PB2, -548		| a second one, for control and kill calls
	.set G_SW, -600			| the square-wave record
	.set G_FT, -672			| the FTSynthRec (mode, pointer)
	.set G_FTSND, -736		| the FTSoundRec, 50 bytes
	.set G_WAVE, -1000		| a 256-byte wave table: a square wave
	.set G_FLAG, -1004		| long: set by the completion routine
	.set G_FLAT, -1260		| a 256-byte wave table of silence
	.set G_FF, -1800		| the free-form record: mode, fcount, 400 bytes
	.set BELOW_A5, 1840
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, big-endian, the file SDV1.result (32 bytes of words and longs).
	.set R_MAGIC, 0			| 'SDV1'
	.set R_STEP, 4			| word: the check that failed, 0 when all passed
	.set R_REF, 6			| word: ioRefNum PBOpen of .Sound gave
	.set R_SW, 8			| word: ioResult of the synchronous square-wave write
	.set R_FT, 10			| word: of the four-tone write
	.set R_FF, 12			| word: of the free-form write
	.set R_ASYNC, 14		| word: ioResult of the asynchronous write after it ended
	.set R_FLAG, 16			| word: the completion routine ran
	.set R_VOL, 18			| word: SdVolume after the volume call (low three bits)
	.set R_CTRL, 20			| word: the result of an unknown control code
	.set R_KILL, 22			| word: ioResult of the write that was killed
	.set R_BASE, 24			| long: SoundBase
	.set R_ROM85, 28		| word: ROM85 after the program wrote silence through SoundBase
	.set R_SDVOL, 30		| word: SdVolume as the program started
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x53445631

	.set PB_SIZE, 128
	.set IO_COMPLETION, 12
	.set IO_RESULT, 16
	.set IO_NAMEPTR, 18
	.set IO_REFNUM, 24
	.set IO_CSCODE, 26
	.set IO_CSPARAM, 28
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

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the sound fixture (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the stack frames follow Inside Macintosh volume I "Using Assembly Language" (I-90, I-91); the Sound Manager's
| records and selectors are those of Inside Macintosh: Sound.
	.set _LoadSeg, 0xA9F0
	.set _NewPtrClear, 0xA31E
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _InitGraf, 0xA86E
	.set _TickCount, 0xA975
	.set _SoundDispatch, 0xA800
	.set _SndDisposeChannel, 0xA801
	.set _SndDoImmediate, 0xA804
	.set _SndNewChannel, 0xA807

	.set SEL_VERSION, 0x000C0008
	.set SEL_PLAYDBL, 0x04200008
	.set FRAMES, 2048
	.set SAMPLED_SYNTH, 5
	.set INIT_MONO_NODROP_NOINTERP, 0x8C
	.set QUIET_CMD, 3
	.set RUN_TICKS, 150		| about 2.5 seconds of sound

	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

	.set G_QD_THEPORT, -4
	.set G_RECORD, -240		| the result record, RECORD_SIZE bytes (below the 206 bytes of QuickDraw globals under A5)
	.set G_CHAN, -244		| long: the SndChannelPtr
	.set G_CMD, -252		| a SndCommand, 8 bytes
	.set G_HDR, -276		| a SndDoubleBufferHeader, 24 bytes
	.set G_BUF1, -280		| long: the first buffer
	.set G_BUF2, -284		| long: the second buffer
	.set G_PB, -420			| an HFS parameter block, 128 bytes
	.set BELOW_A5, 420
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file SNDALIGN1.result.
	.set R_MAGIC, 0			| 'SND1'
	.set R_STEP, 4			| word: the check that failed (1 to 99), 0 when all passed
	.set R_VERSION, 6		| word: the major revision of SndSoundManagerVersion
	.set R_CALLS, 8			| long: how many times the double-back procedure ran
	.set R_ERR, 12			| word: the result of SndPlayDoubleBuffer
	.set RECORD_SIZE, 32
	.set RECORD_MAGIC, 0x534E4431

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

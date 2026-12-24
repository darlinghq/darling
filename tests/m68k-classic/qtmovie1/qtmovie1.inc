| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the Movie Toolbox fixture qtmovie1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
| (Multiversal, MIT); the selectors are those of quicktime-extra.yaml and Multiversal; frames follow Inside Macintosh volume I "Using Assembly Language"
| (I-90, I-91).
	.set _LoadSeg, 0xA9F0
	.set _ExitToShell, 0xA9F4
	.set _HCreate, 0xA208
	.set _HOpen, 0xA200
	.set _Write, 0xA003
	.set _Close, 0xA001
	.set _Gestalt, 0xA1AD
	.set _TickCount, 0xA975
	.set _HighLevelFSDispatch, 0xAA52
	.set _QuickTimeDispatch, 0xAAAA

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_RECORD, -176		| the result record, RECORD_SIZE bytes
	.set G_PB, -304			| an HFS parameter block, 128 bytes
	.set G_SPEC, -376		| an FSSpec, 70 bytes
	.set G_MOVIE, -380		| long: the movie
	.set G_REF, -382		| word: the movie file
	.set G_DEADLINE, -386		| long: TickCount at which the playback loop gives up
	.set BELOW_A5, 392
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file QTMOVIE1.result.
	.set R_MAGIC, 0			| 'QTM1'
	.set R_STAGE, 4			| word: the number of the last step that was reached
	.set R_GESTALT_ERR, 6		| word: Gestalt('qtim')
	.set R_GESTALT, 8		| long: its response
	.set R_ENTER, 12		| word: EnterMovies
	.set R_SPEC, 14			| word: FSMakeFSSpec
	.set R_OPEN, 16			| word: OpenMovieFile
	.set R_NEW, 18			| word: NewMovieFromFile
	.set R_SCALE, 20		| long: GetMovieTimeScale
	.set R_DURATION, 24		| long: GetMovieDuration
	.set R_DONE, 28			| word: IsMovieDone after the playback loop (1)
	.set R_CLOSE, 30		| word: CloseMovieFile
	.set R_TIME, 32			| long: GetMovieTime at the end
	.set RECORD_SIZE, 36
	.set RECORD_MAGIC, 0x51544D31

	.set PB_SIZE, 128
	.set IO_NAMEPTR, 18
	.set IO_PERMSSN, 27
	.set IO_BUFFER, 32
	.set IO_REQCOUNT, 36
	.set IO_POSMODE, 44
	.set IO_POSOFFSET, 46
	.set FS_RD_PERM, 1
	.set FS_WR_PERM, 2
	.set FS_FROM_START, 1
	.set DUP_FN_ERR, -48

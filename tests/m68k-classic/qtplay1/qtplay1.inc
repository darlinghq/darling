| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| Constants of the movie controller fixture qtplay1 (our own source, GNU as syntax for m68k-elf). Trap words are the generated ones of tools/classic-gen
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
	.set _ComponentDispatch, 0xA82A
	.set _InitGraf, 0xA86E
	.set _InitFonts, 0xA8FE
	.set _InitWindows, 0xA912
	.set _InitMenus, 0xA930
	.set _TEInit, 0xA9CC
	.set _InitDialogs, 0xA97B
	.set _NewCWindow, 0xAA45
	.set _SetPort, 0xA873
	.set _WaitNextEvent, 0xA860
	.set _GetCPixel, 0xAA17

| The jump table: one routine in segment 1.
	.set JT_OFFSET, 32
	.set JT_ENTRIES, 1
	.set JT_LENGTH, JT_ENTRIES * 8
	.set ENTRY_OFFSET, 0

| The A5 world.
	.set G_QD_THEPORT, -4
	.set G_RECORD, -320		| the result record, RECORD_SIZE bytes
	.set G_PB, -448			| an HFS parameter block, 128 bytes
	.set G_SPEC, -520		| an FSSpec, 70 bytes
	.set G_MOVIE, -524		| long: the movie
	.set G_REF, -526		| word: the movie file
	.set G_DEADLINE, -530		| long: TickCount at which the playback loop gives up
	.set G_WINDOW, -534
	.set G_MC, -538			| long: the movie controller
	.set G_RECT, -546
	.set G_DESC, -566		| a ComponentDescription
	.set G_EVENT, -582
	.set G_COLOR, -588
	.set G_TIMEREC, -604
	.set BELOW_A5, 608
	.set ABOVE_A5, JT_OFFSET + JT_LENGTH

| The result record, written big-endian to the file QTPLAY1.result.
	.set R_MAGIC, 0			| 'QTP1'
	.set R_STAGE, 4			| word
	.set R_FOUND, 6			| word: FindNextComponent found one (1)
	.set R_DEFAULT, 8		| word: OpenDefaultComponent and CloseComponent worked (1)
	.set R_NEW, 10			| word: NewMovieFromFile
	.set R_MC, 12			| word: NewMovieController gave one (1)
	.set R_VISIBLE, 14		| long: MCGetVisible
	.set R_BOUNDS, 18		| Rect: MCGetControllerBoundsRect
	.set R_PLAY, 26			| long: MCDoAction(mcActionPlay)
	.set R_FIRST, 30		| RGBColor: a movie pixel while the first half plays
	.set R_DONE, 36			| word: the movie finished (1)
	.set R_LAST, 38			| RGBColor: the pixel after playing
	.set R_BACK, 44			| RGBColor: after mcActionGoToTime 0 and MCIdle
	.set R_MOVED, 50		| RGBColor: at the new place after MCSetControllerBoundsRect
	.set R_BOUNDS2, 56		| Rect: the bounds then
	.set R_EVENTS, 64		| word: MCIsPlayerEvent was called (1)
	.set R_SET, 68			| long: MCSetActionFilterWithRefCon
	.set R_CALLS, 72		| word: calls of the filter
	.set R_ARGS, 74			| word: it was given the controller and the reference constant (1)
	.set R_IDLE, 76			| word: it saw mcActionIdle (1)
	.set R_SCALE, 78		| long: the scale in the TimeRecord of mcActionGoToTime
	.set R_VOL_BEFORE, 82		| word: the volume before the filters
	.set R_VOL_FILTERED, 84		| word: after a suppressed mcActionSetVolume
	.set R_VOL_OLD, 86		| word: the same with the older filter
	.set R_VOL_REMOVED, 88		| word: with no filter
	.set R_OLD_CALLS, 90		| word: mcActionSetVolume seen by the older filter
	.set R_GETMOVIE, 92		| word: MCGetMovie gave the movie (1)
	.set R_ENDED, 94		| word: the filter saw the stop at the end of the movie (1)
	.set RECORD_SIZE, 96
	.set FILTER_REFCON, 0x51544643
	.set RECORD_MAGIC, 0x51545031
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

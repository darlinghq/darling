| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Movie Toolbox fixture qtmovie1 (Inside Macintosh: QuickTime, chapter 2, "Movie Toolbox"). It asks Gestalt for QuickTime, opens the movie file
| qtmovie1.mov beside the application, makes a movie from it, plays it with StartMovie and MoviesTask until IsMovieDone (at most 30 seconds) and closes it. Every
| Movie Toolbox call is _QuickTimeDispatch with the selector in D0. The record is written to "QTMOVIE1.result".
	.include "qtmovie1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro QT selector
	move.w #\selector,d0
	.word _QuickTimeDispatch
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.w #1,G_RECORD + R_STAGE(a5)
	move.l #0x7174696D,d0		| 'qtim'
	.word _Gestalt
	move.w d0,G_RECORD + R_GESTALT_ERR(a5)
	move.l a0,G_RECORD + R_GESTALT(a5)

	move.w #2,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	QT 0x0001			| EnterMovies
	move.w (sp)+,G_RECORD + R_ENTER(a5)

	move.w #3,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	clr.w -(sp)			| vRefNum 0: the default volume
	clr.l -(sp)			| dirID 0: the default directory
	pea movie_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0			| FSMakeFSSpec
	.word _HighLevelFSDispatch
	move.w (sp)+,G_RECORD + R_SPEC(a5)

	move.w #4,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_SPEC(a5)
	pea G_REF(a5)
	move.w #FS_RD_PERM*256+0x77,-(sp)	| a SInt8 is the high byte of its word, as MOVE.B x,-(SP) pushes it; the low byte is noise
	QT 0x0192			| OpenMovieFile
	move.w (sp)+,G_RECORD + R_OPEN(a5)
	bne finish

	move.w #5,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	pea G_MOVIE(a5)
	move.w G_REF(a5),-(sp)
	clr.l -(sp)			| resId NIL
	clr.l -(sp)			| resName NIL
	move.w #1,-(sp)			| newMovieActive
	clr.l -(sp)			| dataRefWasChanged NIL
	QT 0x00F0			| NewMovieFromFile
	move.w (sp)+,G_RECORD + R_NEW(a5)
	bne finish

	move.w #6,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	move.l G_MOVIE(a5),-(sp)
	QT 0x0029			| GetMovieTimeScale
	move.l (sp)+,G_RECORD + R_SCALE(a5)
	clr.l -(sp)
	move.l G_MOVIE(a5),-(sp)
	QT 0x002B			| GetMovieDuration
	move.l (sp)+,G_RECORD + R_DURATION(a5)

	move.w #7,G_RECORD + R_STAGE(a5)
	move.l G_MOVIE(a5),-(sp)
	QT 0x000B			| StartMovie
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	add.l #30 * 60,d0
	move.l d0,G_DEADLINE(a5)
1:	move.l G_MOVIE(a5),-(sp)
	clr.l -(sp)
	QT 0x0005			| MoviesTask
	clr.w -(sp)
	move.l G_MOVIE(a5),-(sp)
	QT 0x00DD			| IsMovieDone
	move.w (sp)+,d0
	lsr.w #8,d0			| a Boolean result is the high byte of its word
	and.w #1,d0
	move.w d0,G_RECORD + R_DONE(a5)
	bne 2f
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l G_DEADLINE(a5),d0
	blt 1b

2:	move.w #8,G_RECORD + R_STAGE(a5)
	clr.l -(sp)
	move.l G_MOVIE(a5),-(sp)
	clr.l -(sp)			| no TimeRecord
	QT 0x0039			| GetMovieTime
	move.l (sp)+,G_RECORD + R_TIME(a5)
	move.l G_MOVIE(a5),-(sp)
	QT 0x0023			| DisposeMovie
	clr.w -(sp)
	move.w G_REF(a5),-(sp)
	QT 0x00D5			| CloseMovieFile
	move.w (sp)+,G_RECORD + R_CLOSE(a5)
	QT 0x0002			| ExitMovies
	move.w #9,G_RECORD + R_STAGE(a5)

finish:
	bsr write_result
	.word _ExitToShell

write_result:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne 20f
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne 20f
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
20:	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
movie_name:	.byte 12
	.ascii "qtmovie1.mov"
	.even
result_name:	.byte 15
	.ascii "QTMOVIE1.result"

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the movie controller fixture qtplay1 (Inside Macintosh: QuickTime Components, chapter 2, "Movie Controller Components").
| It looks for a component of type 'play' with the Component Manager, opens the movie qtplay1.mov beside the application in a window,
| gives it a controller, plays it with MCDoAction and MCIsPlayerEvent and reads pixels of the movie. The controller's functions are
| component calls (_ComponentDispatch with D0 = 0; Universal Interfaces Movies.h). The controller has action filters of 68k code
| (MCSetActionFilterWithRefCon, then MCSetActionFilter): each sees the actions and suppresses mcActionSetVolume.
| The record is written to "QTPLAY1.result".
	.include "qtplay1.inc"
	.text
seg1_start:
	.word 0, 1

	.macro QT selector
	move.w #\selector,d0
	.word _QuickTimeDispatch
	.endm

	.macro CM selector
	moveq #\selector,d0
	.word _ComponentDispatch
	.endm

	| A request of the controller: clr.l result, the instance, then the parameters, then MCEND.
	.macro MCBEGIN
	clr.l -(sp)
	move.l G_MC(a5),-(sp)
	.endm

	.macro MCEND size, selector
	move.l #\size*65536+\selector,-(sp)
	moveq #0,d0
	.word _ComponentDispatch
	.endm

	| MCDoAction(mc, action, value or address)
	.macro VOLSET value
	MCBEGIN
	move.w #14,-(sp)		| mcActionSetVolume
	move.l #\value,-(sp)
	MCEND 6, 9
	addq.l #4,sp
	.endm

	.macro VOLGET field
	MCBEGIN
	move.w #15,-(sp)		| mcActionGetVolume
	pea G_RECORD + \field(a5)
	MCEND 6, 9
	addq.l #4,sp
	.endm

	| The pixel at (h, v) of the window, into the record
	.macro PIXEL h, v, field
	move.w #\h,-(sp)
	move.w #\v,-(sp)
	pea G_RECORD + \field(a5)
	.word _GetCPixel
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	| The component is there before any call of the Movie Toolbox
	move.w #1,G_RECORD + R_STAGE(a5)
	lea G_DESC(a5),a0
	move.l #0x706C6179,(a0)+	| 'play'
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l (a0)+
	clr.l -(sp)
	clr.l -(sp)			| previous: none
	pea G_DESC(a5)
	CM 0x04				| FindNextComponent
	move.l (sp)+,d0
	beq finish
	move.w #1,G_RECORD + R_FOUND(a5)

	clr.l -(sp)
	move.l #0x706C6179,-(sp)
	clr.l -(sp)
	CM 0x21				| OpenDefaultComponent
	move.l (sp)+,d0
	beq finish
	clr.w -(sp)
	move.l d0,-(sp)
	CM 0x08				| CloseComponent
	tst.w (sp)+
	bne finish
	move.w #1,G_RECORD + R_DEFAULT(a5)

	move.w #2,G_RECORD + R_STAGE(a5)
	move.l #0x00280028,G_RECT(a5)
	move.l #0x00C80140,G_RECT + 4(a5)
	clr.l -(sp)
	clr.l -(sp)			| wStorage NIL
	pea G_RECT(a5)
	pea title(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #4,-(sp)			| noGrowDocProc
	move.l #-1,-(sp)
	clr.w -(sp)			| no close box
	clr.l -(sp)
	.word _NewCWindow
	move.l (sp)+,G_WINDOW(a5)
	beq finish
	move.l G_WINDOW(a5),-(sp)
	.word _SetPort

	move.w #3,G_RECORD + R_STAGE(a5)
	clr.w -(sp)
	QT 0x0001			| EnterMovies
	addq.l #2,sp
	clr.w -(sp)
	clr.w -(sp)
	clr.l -(sp)
	pea movie_name(pc)
	pea G_SPEC(a5)
	moveq #1,d0			| FSMakeFSSpec
	.word _HighLevelFSDispatch
	addq.l #2,sp
	clr.w -(sp)
	pea G_SPEC(a5)
	pea G_REF(a5)
	move.w #FS_RD_PERM*256+0x77,-(sp)	| a SInt8 is the high byte of its word, as MOVE.B x,-(SP) pushes it; the low byte is noise
	QT 0x0192			| OpenMovieFile
	move.w (sp)+,G_RECORD + R_NEW(a5)
	bne finish
	clr.w -(sp)
	pea G_MOVIE(a5)
	move.w G_REF(a5),-(sp)
	clr.l -(sp)
	clr.l -(sp)
	move.w #1,-(sp)			| newMovieActive
	clr.l -(sp)
	QT 0x00F0			| NewMovieFromFile
	move.w (sp)+,G_RECORD + R_NEW(a5)
	bne finish

	move.w #4,G_RECORD + R_STAGE(a5)
	move.l #0x00000000,G_RECT(a5)
	move.l #0x00400040,G_RECT + 4(a5)	| 64 high: the movie's 48 and the bar
	clr.l -(sp)
	move.l G_MOVIE(a5),-(sp)
	pea G_RECT(a5)
	move.l #1,-(sp)			| mcTopLeftMovie
	QT 0x018A			| NewMovieController
	move.l (sp)+,G_MC(a5)
	beq finish
	move.w #1,G_RECORD + R_MC(a5)

	MCBEGIN
	MCEND 0, 14			| MCGetVisible
	move.l (sp)+,G_RECORD + R_VISIBLE(a5)
	MCBEGIN
	pea G_RECORD + R_BOUNDS(a5)
	MCEND 4, 16			| MCGetControllerBoundsRect
	addq.l #4,sp

	| The filter with a reference constant: the volume stays as it was
	VOLGET R_VOL_BEFORE
	MCBEGIN
	pea action_filter(pc)
	move.l #FILTER_REFCON,-(sp)
	MCEND 8, 45			| MCSetActionFilterWithRefCon
	move.l (sp)+,G_RECORD + R_SET(a5)
	VOLSET 0x40
	VOLGET R_VOL_FILTERED

	move.w #5,G_RECORD + R_STAGE(a5)
	MCBEGIN
	clr.w -(sp)			| MCGetMovie(mc) is MCGetIndMovie(mc, 0)
	MCEND 2, 5
	move.l (sp)+,d0
	cmp.l G_MOVIE(a5),d0
	bne 9f
	move.w #1,G_RECORD + R_GETMOVIE(a5)
9:	MCBEGIN
	move.w #8,-(sp)			| mcActionPlay
	move.l #0x00010000,-(sp)	| normal rate
	MCEND 6, 9			| MCDoAction
	move.l (sp)+,G_RECORD + R_PLAY(a5)

	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	add.l #30 * 60,d0
	move.l d0,G_DEADLINE(a5)
	move.w #0,d7			| the first pixel has been read
loop:
	clr.w -(sp)
	move.w #-1,-(sp)		| everyEvent
	pea G_EVENT(a5)
	move.l #2,-(sp)
	clr.l -(sp)
	.word _WaitNextEvent
	addq.l #2,sp
	MCBEGIN
	pea G_EVENT(a5)
	MCEND 4, 7			| MCIsPlayerEvent
	addq.l #4,sp
	move.w #1,G_RECORD + R_EVENTS(a5)
	tst.w d7
	bne 3f
	PIXEL 8, 8, R_FIRST
	move.w #1,d7
3:	clr.w -(sp)
	move.l G_MOVIE(a5),-(sp)
	QT 0x00DD			| IsMovieDone
	move.w (sp)+,d0
	lsr.w #8,d0
	and.w #1,d0
	move.w d0,G_RECORD + R_DONE(a5)
	bne 4f
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l G_DEADLINE(a5),d0
	blt loop

4:	MCBEGIN				| the movie may have ended after the controller last ran:
	MCEND 0, 26			| MCIdle, so that it sees the end and stops the movie
	addq.l #4,sp
	move.w #6,G_RECORD + R_STAGE(a5)
	PIXEL 8, 8, R_LAST
	clr.l G_TIMEREC(a5)
	clr.l G_TIMEREC + 4(a5)
	move.l #600,G_TIMEREC + 8(a5)
	clr.l G_TIMEREC + 12(a5)
	MCBEGIN
	move.w #12,-(sp)		| mcActionGoToTime
	pea G_TIMEREC(a5)
	MCEND 6, 9
	addq.l #4,sp
	MCBEGIN
	MCEND 0, 26			| MCIdle
	addq.l #4,sp
	PIXEL 8, 8, R_BACK

	move.w #7,G_RECORD + R_STAGE(a5)
	move.l #0x00640064,G_RECT(a5)	| (100, 100)
	move.l #0x00A400A4,G_RECT + 4(a5)
	MCBEGIN
	pea G_RECT(a5)
	MCEND 4, 17			| MCSetControllerBoundsRect
	addq.l #4,sp
	PIXEL 108, 108, R_MOVED
	MCBEGIN
	pea G_RECORD + R_BOUNDS2(a5)
	MCEND 4, 16
	addq.l #4,sp

	| The older form, without a reference constant; then no filter at all
	MCBEGIN
	pea old_filter(pc)
	MCEND 4, 8			| MCSetActionFilter
	addq.l #4,sp
	VOLSET 0x40
	VOLGET R_VOL_OLD
	MCBEGIN
	clr.l -(sp)
	MCEND 4, 8
	addq.l #4,sp
	VOLSET 0x40
	VOLGET R_VOL_REMOVED

	move.w #8,G_RECORD + R_STAGE(a5)
	move.l G_MC(a5),-(sp)
	QT 0x018B			| DisposeMovieController
	move.l G_MOVIE(a5),-(sp)
	QT 0x0023			| DisposeMovie
	move.w #9,G_RECORD + R_STAGE(a5)

finish:
	bsr write_result
	.word _ExitToShell

| FUNCTION filter(mc: MovieController; action: INTEGER; params: Ptr; refCon: LongInt): Boolean
action_filter:
	addq.w #1,G_RECORD + R_CALLS(a5)
	move.l 14(sp),d0
	cmp.l G_MC(a5),d0
	bne 5f
	cmp.l #FILTER_REFCON,4(sp)
	bne 5f
	move.w #1,G_RECORD + R_ARGS(a5)
5:	cmp.w #1,12(sp)			| mcActionIdle
	bne 6f
	move.w #1,G_RECORD + R_IDLE(a5)
6:	cmp.w #12,12(sp)		| mcActionGoToTime: the scale of its TimeRecord
	bne 7f
	move.l 8(sp),a0
	move.l 8(a0),G_RECORD + R_SCALE(a5)
7:	cmp.w #8,12(sp)			| mcActionPlay with rate 0: the movie reached its end
	bne 71f
	tst.l 8(sp)
	bne 71f
	move.w #1,G_RECORD + R_ENDED(a5)
71:	moveq #0,d0
	cmp.w #14,12(sp)		| mcActionSetVolume
	seq d0
	and.b #1,d0
	move.l (sp)+,a0
	lea 14(sp),sp
	move.b d0,(sp)
	jmp (a0)

| FUNCTION filter(mc: MovieController; VAR action: INTEGER; params: Ptr): Boolean
old_filter:
	move.l 8(sp),a0
	moveq #0,d0
	cmp.w #14,(a0)
	seq d0
	and.b #1,d0
	beq 8f
	move.l 12(sp),d1
	cmp.l G_MC(a5),d1
	bne 8f
	addq.w #1,G_RECORD + R_OLD_CALLS(a5)
8:	move.l (sp)+,a0
	lea 12(sp),sp
	move.b d0,(sp)
	jmp (a0)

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
movie_name:	.byte 11
	.ascii "qtplay1.mov"
	.even
result_name:	.byte 14
	.ascii "QTPLAY1.result"
	.even
title:		.byte 7
	.ascii "qtplay1"

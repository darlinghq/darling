| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the fixture of a Sound Driver record that changes while it plays: a pure 68k application that plays four notes the way Inside
| Macintosh volume II recommends ("Using the Sound Driver"), with one asynchronous write of a four-tone record whose rate it changes for
| each note. The record's duration is 50 ticks at first and the program stores 10 on every tick after that, so the sound goes on for as
| long as it does so (the quirk in classic_sounddrv.c). At the end of each note of 20 ticks it counts the changes of level in the main
| sound buffer, the samples of one tick. Then it lets the sound end. It writes the result record to the file "SDV2.result".
	.include "sndrv2.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	pea G_QD_THEPORT(a5)
	.word _InitGraf

	| the wave tables: 128 bytes of 0xC0 then 128 of 0x40, and a flat one
	lea G_WAVE(a5),a0
	lea G_FLAT(a5),a1
	moveq #127,d0
1:	move.b #0xC0,(a0)+
	move.b #0x80,(a1)+
	dbra d0,1b
	moveq #127,d0
1:	move.b #0x40,(a0)+
	move.b #0x80,(a1)+
	dbra d0,1b

	bsr clear_pb
	lea driver_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _Open
	tst.w d0
	beq 1f
	moveq #1,d0
	bra fail
1:	| the record: one voice sounds, three are flat
	lea G_FTSND(a5),a3
	move.l a3,a0
	moveq #11,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.w #50,(a3)
	move.l #RATE_440,2(a3)
	lea G_WAVE(a5),a0
	move.l a0,34(a3)
	lea G_FLAT(a5),a0
	move.l a0,38(a3)
	move.l a0,42(a3)
	move.l a0,46(a3)
	lea G_FT(a5),a1
	move.w #1,(a1)			| ftMode
	move.l a3,2(a1)
	bsr clear_pb
	move.w #-4,G_PB + IO_REFNUM(a5)
	move.l a1,G_PB + IO_BUFFER(a5)
	move.l #6,G_PB + IO_REQCOUNT(a5)
	lea G_PB(a5),a0
	.word _WriteAsync
	tst.w d0
	beq 1f
	moveq #2,d0
	bra fail
1:
	lea rates(pc),a2
	lea G_RECORD + R_EDGES(a5),a4
	moveq #3,d4
note:
	move.l (a2)+,2(a3)
	moveq #19,d5
1:	bsr next_tick
	move.w #10,(a3)
	dbra d5,1b
	bsr edges
	move.w d0,(a4)+
	dbra d4,note
	move.w G_PB + IO_RESULT(a5),G_RECORD + R_RUN(a5)

	| no more stores: the sound ends
	moveq #0,d5
1:	cmp.w #1,G_PB + IO_RESULT(a5)
	bne 2f
	bsr next_tick
	addq.w #1,d5
	cmp.w #120,d5
	blt 1b
2:	move.w d5,G_RECORD + R_LAST(a5)
	move.w G_PB + IO_RESULT(a5),G_RECORD + R_RESULT(a5)
	move.w (a3),G_RECORD + R_LEFT(a5)
	moveq #3,d5
1:	bsr next_tick
	dbra d5,1b
	bsr edges
	move.w d0,G_RECORD + R_AFTER(a5)
	bra done
fail:
	move.w d0,G_RECORD + R_STEP(a5)
done:
	bsr write_result
	.word _ExitToShell

| waits until TickCount changes
next_tick:
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d3
1:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d3,d0
	beq 1b
	rts

| d0 = how often the level changes in the 370 samples of the main sound buffer (the high bytes of its words)
edges:
	move.l 0x266,a0			| SoundBase
	moveq #0,d0
	move.w #368,d1
	move.b (a0),d2
1:	addq.l #2,a0
	cmp.b (a0),d2
	beq 2f
	addq.w #1,d0
	move.b (a0),d2
2:	dbra d1,1b
	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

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

set_name:
	lea result_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	rts

	.even
rates:	.long RATE_440, RATE_1320, RATE_660, RATE_880
driver_name:	.byte 6
	.ascii ".Sound"
	.even
result_name:	.byte 11
	.ascii "SDV2.result"

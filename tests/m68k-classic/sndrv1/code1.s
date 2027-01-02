| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Sound Driver fixture: a pure 68k application that uses the old Sound Driver the way a 1980s program does. It opens the
| driver ".Sound" (PBOpen: reference number -4), writes a square wave (440 Hz, 1.5 s), a four-tone record (a chord of four square waves of
| 440, 660, 880 and 1320 Hz, 1.5 s) and a free-form record, each with a synchronous write; writes a short sound asynchronously with a
| completion routine; sets the volume through the control call (csCode 2) and reads SdVolume; gets controlErr for an unknown control code;
| kills a long sound (PBKillIO) and reads that write's result (abortErr); and writes silence through SoundBase, the main sound buffer, to
| see that ROM85 is left alone. It writes the result record to the file "SDV1.result". The sound is checked by whoever records the output.
	.include "sndrv1.inc"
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
	clr.w d0
	move.b 0x260,d0
	move.w d0,G_RECORD + R_SDVOL(a5)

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

	| PBOpen(".Sound")
	bsr clear_pb
	lea driver_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _Open
	move.w G_PB + IO_REFNUM(a5),G_RECORD + R_REF(a5)
	cmp.w #-4,G_RECORD + R_REF(a5)
	beq 1f
	moveq #1,d0
	bra fail
1:
	| SoundBase: write silence (0x80 in the high byte of each of the 370 words), then look at ROM85
	move.l 0x266,d0
	move.l d0,G_RECORD + R_BASE(a5)
	cmp.l #0x10000,d0
	bcc 1f
	moveq #2,d0
	bra fail
1:	move.l d0,a0
	move.w #369,d0
2:	move.b #0x80,(a0)
	addq.l #2,a0
	dbra d0,2b
	move.w 0x28E,G_RECORD + R_ROM85(a5)
	tst.w 0x28E
	bpl 1f
	moveq #3,d0
	bra fail
1:
	| the square wave: 440 Hz = 783360 / 1780, amplitude 200, 90 ticks; then a triplet of duration 0 ends the record
	lea G_SW(a5),a0
	move.w #-1,(a0)
	move.w #1780,2(a0)
	move.w #200,4(a0)
	move.w #90,6(a0)
	clr.w 8(a0)
	clr.w 10(a0)
	clr.w 12(a0)
	lea G_SW(a5),a0
	moveq #14,d1
	bsr write_sync
	move.w d0,G_RECORD + R_SW(a5)
	bne 1f
	bra 2f
1:	moveq #4,d0
	bra fail
2:
	| the four-tone record: a chord, each voice a square wave table at its own rate
	lea G_FTSND(a5),a0
	move.w #90,(a0)			| fduration, ticks
	move.l #RATE_440,2(a0)
	clr.l 6(a0)
	move.l #RATE_660,10(a0)
	clr.l 14(a0)
	move.l #RATE_880,18(a0)
	clr.l 22(a0)
	move.l #RATE_1320,26(a0)
	clr.l 30(a0)
	lea G_WAVE(a5),a1
	move.l a1,34(a0)
	move.l a1,38(a0)
	move.l a1,42(a0)
	move.l a1,46(a0)
	lea G_FT(a5),a1
	move.w #1,(a1)			| ftMode
	move.l a0,2(a1)
	move.l a1,a0
	moveq #6,d1
	bsr write_sync
	move.w d0,G_RECORD + R_FT(a5)
	beq 1f
	moveq #5,d0
	bra fail
1:
	| the free-form record: fcount 1.0 and 400 bytes of a ramp
	lea G_FF(a5),a0
	clr.w (a0)
	move.l #0x10000,2(a0)
	lea 6(a0),a1
	move.w #399,d0
	moveq #0,d2
2:	move.b d2,(a1)+
	addq.b #1,d2
	dbra d0,2b
	moveq #6,d1
	add.w #400,d1
	bsr write_sync
	move.w d0,G_RECORD + R_FF(a5)
	beq 1f
	moveq #6,d0
	bra fail
1:
	| an asynchronous write with a completion routine: a 10 tick square wave
	clr.l G_FLAG(a5)
	bsr clear_pb
	lea G_SW(a5),a0
	move.w #10,6(a0)
	move.w #-4,G_PB + IO_REFNUM(a5)
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #14,G_PB + IO_REQCOUNT(a5)
	lea completion(pc),a0
	move.l a0,G_PB + IO_COMPLETION(a5)
	lea G_PB(a5),a0
	.word _WriteAsync
	| wait for it to end: ioResult is 1 while it plays
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d3
	add.l #120,d3
2:	cmp.w #1,G_PB + IO_RESULT(a5)
	bne 3f
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d3,d0
	blt 2b
3:	move.w G_PB + IO_RESULT(a5),G_RECORD + R_ASYNC(a5)
	| give the completion routine a moment, it runs from the hardware's thread
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d3
	add.l #20,d3
4:	tst.l G_FLAG(a5)
	bne 5f
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d3,d0
	blt 4b
5:	move.w G_FLAG + 2(a5),G_RECORD + R_FLAG(a5)
	tst.w G_RECORD + R_ASYNC(a5)
	beq 1f
	moveq #7,d0
	bra fail
1:	cmp.w #1,G_RECORD + R_FLAG(a5)
	beq 1f
	moveq #8,d0
	bra fail
1:
	| the volume: control csCode 2, the level in the first csParam word; SdVolume follows
	bsr clear_pb2
	move.w #-4,G_PB2 + IO_REFNUM(a5)
	move.w #2,G_PB2 + IO_CSCODE(a5)
	move.w #5,G_PB2 + IO_CSPARAM(a5)
	lea G_PB2(a5),a0
	.word _Control
	tst.w d0
	beq 1f
	moveq #9,d0
	bra fail
1:	clr.w d0
	move.b 0x260,d0
	and.w #7,d0
	move.w d0,G_RECORD + R_VOL(a5)
	cmp.w #5,d0
	beq 1f
	moveq #10,d0
	bra fail
1:	| back to full volume for the rest
	move.w #7,G_PB2 + IO_CSPARAM(a5)
	lea G_PB2(a5),a0
	.word _Control
	| an unknown control code
	move.w #99,G_PB2 + IO_CSCODE(a5)
	lea G_PB2(a5),a0
	.word _Control
	move.w d0,G_RECORD + R_CTRL(a5)
	cmp.w #-17,d0
	beq 1f
	moveq #11,d0
	bra fail
1:
	| a long sound, killed: the write ends with abortErr
	bsr clear_pb
	lea G_SW(a5),a0
	move.w #600,6(a0)
	move.w #-4,G_PB + IO_REFNUM(a5)
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #14,G_PB + IO_REQCOUNT(a5)
	lea G_PB(a5),a0
	.word _WriteAsync
	bsr clear_pb2
	move.w #-4,G_PB2 + IO_REFNUM(a5)
	lea G_PB2(a5),a0
	.word _KillIO
	move.w G_PB + IO_RESULT(a5),G_RECORD + R_KILL(a5)
	cmp.w #-27,G_RECORD + R_KILL(a5)
	beq done
	moveq #12,d0
fail:
	move.w d0,G_RECORD + R_STEP(a5)
done:
	bsr write_result
	.word _ExitToShell

| the completion routine (a register-based routine: the result in D0, the block in A0): sets the flag to 1
completion:
	move.l #1,G_FLAG(a5)
	rts

| a0 = the record, d1 = its length: a synchronous write to the Sound Driver; d0 = ioResult
write_sync:
	movem.l a0/d1,-(sp)
	bsr clear_pb
	movem.l (sp)+,a0/d1
	move.w #-4,G_PB + IO_REFNUM(a5)
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l d1,G_PB + IO_REQCOUNT(a5)
	lea G_PB(a5),a0
	.word _Write
	move.w G_PB + IO_RESULT(a5),d0
	rts

clear_pb:
	lea G_PB(a5),a0
	moveq #PB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	rts

clear_pb2:
	lea G_PB2(a5),a0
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
driver_name:	.byte 6
	.ascii ".Sound"
	.even
result_name:	.byte 11
	.ascii "SDV1.result"

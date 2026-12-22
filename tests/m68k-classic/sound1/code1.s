| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sound fixture: a pure 68k application that plays a double-buffered tone through the Sound Manager's traps. It asks for
| the Sound Manager's version (_SoundDispatch, SndSoundManagerVersion), opens and disposes of a channel of no data type, opens a sampled-synth channel (SndNewChannel) and plays a square wave
| with SndPlayDoubleBuffer: the double-back procedure is 68k code that the Sound Manager calls from the thread of the channel, while this
| program is in its own loop of traps. After about two and a half seconds it checks that the procedure ran several times, silences the
| channel (SndDoImmediate, quietCmd), disposes of it (SndDisposeChannel, which waits for the channel's thread) and writes the result record
| to the file "SOUND1.result". The sound itself is checked by whoever records the sound output.
	.include "sound1.inc"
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

	| SndSoundManagerVersion: the first byte of the NumVersion is the major revision as BCD; 3 or later
	clr.l -(sp)
	move.l #SEL_VERSION,d0
	.word _SoundDispatch
	move.l (sp)+,d1
	moveq #24,d2
	lsr.l d2,d1
	move.w d1,G_RECORD + R_VERSION(a5)
	cmp.b #3,d1
	bcc 1f
	moveq #1,d0
	bra fail
1:	| SndNewChannel(@chan, 0, 0, NIL): no data type yet, the sound played on the channel says it (Inside Macintosh: Sound 2-127)
	clr.l G_CHAN(a5)
	subq.l #2,sp
	pea G_CHAN(a5)
	clr.w -(sp)
	clr.l -(sp)
	clr.l -(sp)
	.word _SndNewChannel
	tst.w (sp)+
	beq 1f
	moveq #8,d0
	bra fail
1:	subq.l #2,sp
	move.l G_CHAN(a5),-(sp)
	move.w #0x0100,-(sp)		| quietNow
	.word _SndDisposeChannel
	addq.l #2,sp
	| SndNewChannel(@chan, sampledSynth, initMono + noDrop + noInterp, NIL)
	clr.l G_CHAN(a5)
	subq.l #2,sp
	pea G_CHAN(a5)
	move.w #SAMPLED_SYNTH,-(sp)
	move.l #INIT_MONO_NODROP_NOINTERP,-(sp)
	clr.l -(sp)
	.word _SndNewChannel
	tst.w (sp)+
	beq 1f
	moveq #2,d0
	bra fail
1:	tst.l G_CHAN(a5)
	bne 1f
	moveq #3,d0
	bra fail
1:	| the header: mono, 8 bits, uncompressed, 22050 Hz, two buffers and the double-back procedure
	lea G_HDR(a5),a4
	clr.l (a4)
	clr.l 4(a4)
	move.w #1,(a4)
	move.w #8,2(a4)
	move.l #0x56220000,8(a4)
	move.l #16 + FRAMES,d0
	.word _NewPtrClear
	move.l a0,G_BUF1(a5)
	move.l a0,12(a4)
	bsr fill_buffer
	move.l #16 + FRAMES,d0
	.word _NewPtrClear
	move.l a0,G_BUF2(a5)
	move.l a0,16(a4)
	bsr fill_buffer
	lea doubleback(pc),a0
	move.l a0,20(a4)
	| SndPlayDoubleBuffer(chan, @header)
	subq.l #2,sp
	move.l G_CHAN(a5),-(sp)
	pea G_HDR(a5)
	move.l #SEL_PLAYDBL,d0
	.word _SoundDispatch
	move.w (sp)+,d0
	move.w d0,G_RECORD + R_ERR(a5)
	beq 1f
	moveq #4,d0
	bra fail
1:	| the program does its own work, here only traps, for a while: the double-back procedure is called meanwhile
	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d3
	add.l #RUN_TICKS,d3
2:	clr.l -(sp)
	.word _TickCount
	move.l (sp)+,d0
	cmp.l d3,d0
	blt 2b
	| the procedure counts its calls in the first user data long of both buffers
	move.l G_BUF1(a5),a0
	move.l 8(a0),d1
	move.l G_BUF2(a5),a0
	add.l 8(a0),d1
	move.l d1,G_RECORD + R_CALLS(a5)
	cmp.l #3,d1
	bge 1f
	moveq #5,d0
	bra fail
1:	| SndDoImmediate(chan, quietCmd)
	move.w #QUIET_CMD,G_CMD(a5)
	clr.w G_CMD + 2(a5)
	clr.l G_CMD + 4(a5)
	subq.l #2,sp
	move.l G_CHAN(a5),-(sp)
	pea G_CMD(a5)
	.word _SndDoImmediate
	tst.w (sp)+
	beq 1f
	moveq #6,d0
	bra fail
1:	| SndDisposeChannel(chan, TRUE)
	subq.l #2,sp
	move.l G_CHAN(a5),-(sp)
	move.w #0x0100,-(sp)
	.word _SndDisposeChannel
	tst.w (sp)+
	beq done
	moveq #7,d0
fail:
	move.w d0,G_RECORD + R_STEP(a5)
done:
	bsr write_result
	.word _ExitToShell

| a0 = a SndDoubleBuffer (dbNumFrames, dbFlags, two longs of user data, the samples): ready, FRAMES long, a square wave of 8-bit samples
fill_buffer:
	move.l #FRAMES,(a0)
	move.l #1,4(a0)			| dbBufferReady
	lea 16(a0),a1
	move.w #FRAMES - 1,d0
	moveq #0,d1
3:	move.w d1,d2
	and.w #16,d2
	move.b #0xC0,d5
	tst.w d2
	beq 4f
	move.b #0x40,d5
4:	move.b d5,(a1)+
	addq.w #1,d1
	dbra d0,3b
	rts

| The double-back procedure, a Pascal procedure (chan, buffer): counts the call in the buffer's first user data long and marks it ready
doubleback:
	link a6,#0
	move.l a0,-(sp)
	move.l 8(a6),a0
	move.l #FRAMES,(a0)
	move.l #1,4(a0)
	addq.l #1,8(a0)
	move.l (sp)+,a0
	unlk a6
	move.l (sp),8(sp)		| remove the two parameters under the return address
	addq.w #8,sp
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
result_name:	.byte 13
	.ascii "SOUND1.result"

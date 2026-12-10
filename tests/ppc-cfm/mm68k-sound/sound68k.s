| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 68K routine of the Sound Manager trap test (run.sh): a PowerPC application calls it through CallUniversalProc (C stack frame, the
| phase at 4(A7), the result in D0), and it uses the Sound Manager the way 68K programs do, through its traps. Phase 1: it asks whether
| _SoundDispatch exists, for the Sound Manager's version, opens a sampled-synth channel (SndNewChannel) and plays a square wave with
| SndPlayDoubleBuffer (the double-back routine is 68K code that the Sound Manager calls from its own thread to refill a buffer); it
| returns 0. The PowerPC main lets about a second pass, so that the sound is heard and the double-back routine is called again and
| again, and calls phase 2: it checks that the routine was called, silences the channel with a quietCmd (SndDoImmediate), disposes of
| it (SndDisposeChannel) and returns 1018. A check that fails returns its number (1 to 99) instead. The work block of phase 1 is kept
| in ApplScratch, the 12 bytes of low memory that are the application's own (Inside Macintosh: Operating System Utilities).
|
| Our own source, GNU as syntax for m68k-elf. The trap words are the ones of Multiversal's definitions (MIT); the Pascal stack frames
| are those of Inside Macintosh Volume I, "Using Assembly Language" (pp. I-90 and I-91); the records (SndCommand, SndDoubleBufferHeader
| and SndDoubleBuffer) and the selectors are those of Inside Macintosh: Sound and Multiversal's Sound Manager definitions.

	.set _NewPtrClear, 0xA31E
	.set _GetToolTrapAddress, 0xA746
	.set _SoundDispatch, 0xA800
	.set _SndDisposeChannel, 0xA801
	.set _SndDoImmediate, 0xA804
	.set _SndNewChannel, 0xA807
	.set _Unimplemented, 0xA89F

	.set ApplScratch, 0x0A78
	.set SEL_VERSION, 0x000C0008
	.set SEL_PLAYDBL, 0x04200008

	.set FRAMES, 2048
	.set SAMPLED_SYNTH, 5
	.set INIT_MONO_NODROP_NOINTERP, 0x8C
	.set QUIET_CMD, 3

| the work block (NewPtrClear): the channel, a SndCommand and a SndDoubleBufferHeader
	.set W_CHAN, 0
	.set W_CMD, 4
	.set W_HDR, 12
	.set W_SIZE, 48

	.macro fail n
	moveq #\n,d0
	bra done
	.endm

	.text
	.global start
start:
	link a6,#0
	movem.l d3-d7/a2-a4,-(sp)
	cmp.l #2,8(a6)
	beq phase2
	move.l #W_SIZE,d0
	.word _NewPtrClear
	move.l a0,a3
	move.l a3,ApplScratch.w
	lea W_HDR(a3),a4

	| the trap exists: its address differs from the one _Unimplemented has
	move.w #_SoundDispatch,d0
	.word _GetToolTrapAddress
	move.l a0,a2
	move.w #_Unimplemented,d0
	.word _GetToolTrapAddress
	cmp.l a2,a0
	bne 1f
	fail 1
1:	| the speaker volume of the Sound Driver (SdVolume, 0 to 7), which programs that mix sound by themselves read: not the muted 0
	tst.b 0x260.w
	bne 1f
	fail 9
1:	| SndSoundManagerVersion: 3.0 or later (the first byte of the NumVersion, the major revision as BCD)
	clr.l -(sp)
	move.l #SEL_VERSION,d0
	.word _SoundDispatch
	move.l (sp)+,d1
	moveq #24,d2
	lsr.l d2,d1
	cmp.b #3,d1
	bcc 1f
	fail 2
1:	| SndNewChannel(@chan, sampledSynth, initMono + noDrop + noInterp, NIL)
	subq.l #2,sp
	pea W_CHAN(a3)
	move.w #SAMPLED_SYNTH,-(sp)
	move.l #INIT_MONO_NODROP_NOINTERP,-(sp)
	clr.l -(sp)
	.word _SndNewChannel
	tst.w (sp)+
	beq 1f
	fail 3
1:	tst.l W_CHAN(a3)
	bne 1f
	fail 4
1:	| the header: mono, 8 bits, uncompressed, 22050 Hz, two buffers and the double-back procedure
	move.w #1,(a4)
	move.w #8,2(a4)
	move.w #0,4(a4)
	move.w #0,6(a4)
	move.l #0x56220000,8(a4)
	move.l #16 + FRAMES,d0
	.word _NewPtrClear
	move.l a0,12(a4)
	bsr fill_buffer
	move.l #16 + FRAMES,d0
	.word _NewPtrClear
	move.l a0,16(a4)
	bsr fill_buffer
	lea doubleback(pc),a0
	move.l a0,20(a4)
	| SndPlayDoubleBuffer(chan, @header)
	subq.l #2,sp
	move.l W_CHAN(a3),-(sp)
	move.l a4,-(sp)
	move.l #SEL_PLAYDBL,d0
	.word _SoundDispatch
	tst.w (sp)+
	beq 1f
	fail 5
1:	moveq #0,d0
	bra done

phase2:
	move.l ApplScratch.w,a3
	lea W_HDR(a3),a4
	| the double-back procedure counts its calls in the user data of the buffers
	move.l 12(a4),a0
	move.l 8(a0),d1
	move.l 16(a4),a0
	add.l 8(a0),d1
	cmp.l #3,d1
	bge 1f
	fail 6
1:	| SndDoImmediate(chan, quietCmd)
	move.w #QUIET_CMD,W_CMD(a3)
	subq.l #2,sp
	move.l W_CHAN(a3),-(sp)
	pea W_CMD(a3)
	.word _SndDoImmediate
	tst.w (sp)+
	beq 1f
	fail 7
1:	| SndDisposeChannel(chan, TRUE)
	subq.l #2,sp
	move.l W_CHAN(a3),-(sp)
	move.w #0x0100,-(sp)
	.word _SndDisposeChannel
	tst.w (sp)+
	beq 1f
	fail 8
1:	move.l #1018,d0
done:
	movem.l (sp)+,d3-d7/a2-a4
	unlk a6
	rts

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

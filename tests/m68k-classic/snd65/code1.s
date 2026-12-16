| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the System beep fixture: a classic application that loads 'snd ' ID 65 with GetResource (the whole resource chain, which ends in
| the System file) and Get1Resource (the application's own file, which has none), plays it with SndPlay on a channel of its own and on a NIL
| channel, and writes the handles and error codes to the file "SND65.result" in its folder.
	.include "snd65.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| GetResource('snd ', 65)
	clr.l -(sp)
	move.l #0x736E6420,-(sp)
	move.w #65,-(sp)
	.word _GetResource
	move.l (sp)+,a4			| a4: the handle (SndPlay wants it, and the Sound Manager may move memory)
	move.l a4,G_RECORD + R_GET_H(a5)
	move.w LM_ResErr,G_RECORD + R_GET_ERR(a5)
	| Get1Resource('snd ', 65)
	clr.l -(sp)
	move.l #0x736E6420,-(sp)
	move.w #65,-(sp)
	.word _Get1Resource
	move.l (sp)+,G_RECORD + R_GET1_H(a5)
	move.w LM_ResErr,G_RECORD + R_GET1_ERR(a5)
	move.l a4,d0
	beq 9f
	move.l a4,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SIZE(a5)

	| a channel of our own
	clr.l G_CHAN(a5)
	clr.w -(sp)
	pea G_CHAN(a5)
	move.w #5,-(sp)			| sampledSynth
	clr.l -(sp)			| init
	clr.l -(sp)			| userRoutine
	.word _SndNewChannel
	move.w (sp)+,G_RECORD + R_NEW(a5)
	tst.w G_RECORD + R_NEW(a5)
	bne 8f
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	move.l a4,-(sp)
	clr.w -(sp)			| async false: returns when the sound has played
	.word _SndPlay
	move.w (sp)+,G_RECORD + R_PLAY(a5)
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	move.w #0x100,-(sp)		| quietNow true
	.word _SndDisposeChannel
	move.w (sp)+,d0
8:	| a NIL channel
	clr.w -(sp)
	clr.l -(sp)
	move.l a4,-(sp)
	clr.w -(sp)
	.word _SndPlay
	move.w (sp)+,G_RECORD + R_PLAY_NIL(a5)
9:	move.w #0xABCD,G_RECORD + R_AFTER(a5)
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
result_name:	.byte 12
	.ascii "SND65.result"

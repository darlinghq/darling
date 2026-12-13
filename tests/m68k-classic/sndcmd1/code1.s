| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sndcmd1 fixture: main. Opens a sampledSynth channel, sends a bufferCmd whose header address has the top byte of a locked handle's master pointer set, disposes of the channel and records the results. Writes the 32-byte result record to the file "SNDCMD1.result" in the default
| directory, then _ExitToShell.
	.include "sndcmd1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	clr.l G_CHAN(a5)
	clr.w -(sp)
	pea G_CHAN(a5)
	move.w #5,-(sp)			| sampledSynth
	clr.l -(sp)			| init
	clr.l -(sp)			| userRoutine
	.word _SndNewChannel
	move.w (sp)+,G_RECORD + R_NEW(a5)
	tst.w G_RECORD + R_NEW(a5)
	bne 9f
	move.w #81,G_CMD(a5)		| bufferCmd
	clr.w G_CMD + 2(a5)
	lea sound_header(pc),a0
	move.l a0,d0
	or.l #0x80000000,d0		| the flag byte of a locked handle's master pointer, in a 24-bit program
	move.l d0,G_CMD + 4(a5)
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	pea G_CMD(a5)
	clr.w -(sp)			| noWait false
	.word _SndDoCommand
	move.w (sp)+,G_RECORD + R_CMD(a5)
	| a header whose samples are at samplePtr 0x24, in low memory, and whose length runs on far past it
	move.w #81,G_CMD(a5)
	clr.w G_CMD + 2(a5)
	lea sound_header_low(pc),a0
	move.l a0,G_CMD + 4(a5)
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	pea G_CMD(a5)
	clr.w -(sp)
	.word _SndDoCommand
	move.w (sp)+,G_RECORD + R_CMD2(a5)
	| a header whose samplePtr is the address of the samples with the flag byte of a master pointer
	move.w #81,G_CMD(a5)
	clr.w G_CMD + 2(a5)
	lea sound_header_flag(pc),a0
	lea sound_data(pc),a1
	move.l a1,d0
	or.l #0x80000000,d0
	move.l d0,(a0)			| samplePtr
	move.l a0,G_CMD + 4(a5)
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	pea G_CMD(a5)
	clr.w -(sp)
	.word _SndDoCommand
	move.w (sp)+,G_RECORD + R_CMD3(a5)
	clr.w -(sp)
	move.l G_CHAN(a5),-(sp)
	move.w #0x100,-(sp)		| quietNow true (a Pascal Boolean is the high byte of its word)
	.word _SndDisposeChannel
	move.w (sp)+,d0
9:	move.w #0xABCD,G_RECORD + R_AFTER(a5)

	| the result file
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	tst.w d0
	beq 10f
	cmp.w #DUP_FN_ERR,d0
	bne finish
10:	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea G_RECORD(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #RECORD_SIZE,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	clr.l G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Write
	lea G_PB(a5),a0
	.word _Close
finish:
	.word _ExitToShell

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

	.even
sound_header:
	.long 0				| samplePtr: the samples follow the header
	.long 8				| length
	.long 0x56220000		| sampleRate: 22050 Hz
	.long 0				| loopStart
	.long 0				| loopEnd
	.byte 0				| encode: stdSH
	.byte 60			| baseFrequency
	.byte 128,128,128,128,128,128,128,128
	.even
sound_header_low:
	.long 0x24			| samplePtr: low memory
	.long 0x050a0041		| length: far more than the block of low memory has
	.long 0x56220000		| sampleRate: 22050 Hz
	.long 0				| loopStart
	.long 0				| loopEnd
	.byte 0				| encode: stdSH
	.byte 60			| baseFrequency
	.even
sound_header_flag:
	.long 0				| samplePtr: filled in by the program
	.long 8				| length
	.long 0x56220000		| sampleRate: 22050 Hz
	.long 0				| loopStart
	.long 0				| loopEnd
	.byte 0				| encode: stdSH
	.byte 60			| baseFrequency
	.even
sound_data:
	.byte 128,128,128,128,128,128,128,128
	.even
result_name:	.byte 15
	.ascii "SNDCMD1.result"

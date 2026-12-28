| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the sndcalls1 fixture: calls of _SoundDispatch (the selector in D0, the parameters pushed in Pascal order under the room
| for the result): SPBRecordToFile and SndRecordToFile, which fail as there is nothing to record from (no recording is started), and
| the output and alert volumes through both forms of their selectors (the low word $0018 of the Universal Interfaces' inline
| definitions, $0024 of Inside Macintosh: Sound). Writes the result record to the file "SNDCALLS1.result" and calls _ExitToShell.
	.include "sndcalls1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.l sp,a3

	clr.w -(sp)				| SPBRecordToFile with no parameter block
	clr.w -(sp)				| the file reference number
	clr.l -(sp)				| the parameter block
	clr.w -(sp)				| not asynchronous
	move.l #0x04240014,d0
	.word _SoundDispatch
	move.w (sp)+,G_RECORD + R_NOBLOCK + 2(a5)

	lea G_SPB(a5),a0			| with a block that names no open device
	moveq #SPB_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	clr.w -(sp)
	clr.w -(sp)
	pea G_SPB(a5)
	clr.w -(sp)
	move.l #0x04240014,d0
	.word _SoundDispatch
	move.w (sp)+,G_RECORD + R_NODEVICE + 2(a5)

	clr.w -(sp)				| SndRecordToFile
	clr.l -(sp)				| no filter procedure
	move.l #0x00640064,-(sp)		| the corner
	move.l #0x62657374,-(sp)		| 'best'
	clr.w -(sp)				| the file reference number
	move.l #0x07080014,d0
	.word _SoundDispatch
	move.w (sp)+,G_RECORD + R_SNDRECORD + 2(a5)

	move.l #0x00800080,d3			| SetDefaultOutputVolume by one form, GetDefaultOutputVolume by the other
	move.l #0x02300024,d4
	move.l #0x022C0018,d5
	bsr set_get
	move.l d0,G_RECORD + R_OUTPUT1(a5)
	move.l #0x00400040,d3
	move.l #0x02300018,d4
	move.l #0x022C0024,d5
	bsr set_get
	move.l d0,G_RECORD + R_OUTPUT2(a5)
	move.l #0x00800080,d3			| the alert volume
	move.l #0x02280024,d4
	move.l #0x02240018,d5
	bsr set_get
	move.l d0,G_RECORD + R_BEEP1(a5)
	move.l #0x00400040,d3
	move.l #0x02280018,d4
	move.l #0x02240024,d5
	bsr set_get
	move.l d0,G_RECORD + R_BEEP2(a5)

	move.l sp,d0
	sub.l a3,d0
	move.l d0,G_RECORD + R_MOVED(a5)
	bsr write_result
	.word _ExitToShell

| sets the volume d3 with the selector d4 and reads it with the selector d5: d0 = what was read
set_get:
	clr.w -(sp)
	move.l d3,-(sp)
	move.l d4,d0
	.word _SoundDispatch
	addq.l #2,sp
	move.l #-1,G_VOLUME(a5)
	clr.w -(sp)
	pea G_VOLUME(a5)
	move.l d5,d0
	.word _SoundDispatch
	addq.l #2,sp
	move.l G_VOLUME(a5),d0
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
result_name:	.byte 16
	.ascii "SNDCALLS1.result"

title:	.byte 1
	.ascii "T"
	.even

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the strhandle1 fixture: main. Makes a string handle of a Pascal string with NewString, reads its size and first byte, replaces the
| marker ^0 in it with Munger (the way a program fills in a template), sets a new string with SetString and disposes of the handle. Writes the
| 64-byte result record to the file "STRHANDLE1.result" in the default directory, then _ExitToShell.
	.include "strhandle1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	clr.l -(sp)			| NewString(template): the result is the handle
	pea template(pc)
	.word _NewString
	move.l (sp)+,d3
	beq write_it
	move.l #1,G_RECORD + R_HANDLE(a5)
	move.l d3,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SIZE_NEW(a5)
	move.l d3,a0
	move.l (a0),a1
	moveq #0,d0
	move.b (a1),d0
	move.l d0,G_RECORD + R_LENGTH(a5)

	clr.l -(sp)			| Munger(h, 1, "^0", 2, "Disk", 4)
	move.l d3,-(sp)
	move.l #1,-(sp)
	pea marker(pc)
	move.l #2,-(sp)
	pea diskname(pc)
	move.l #4,-(sp)
	.word _Munger
	move.l (sp)+,G_RECORD + R_MUNGER(a5)
	move.l d3,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SIZE_MUNGER(a5)
	move.l d3,a0
	move.l (a0),a1
	lea G_RECORD + R_DATA(a5),a2
	moveq #23,d0
2:	move.b (a1)+,(a2)+
	dbra d0,2b

	move.l d3,-(sp)			| SetString(h, "xy")
	pea shortstr(pc)
	.word _SetString
	move.l d3,a0
	.word _GetHandleSize
	move.l d0,G_RECORD + R_SIZE_SET(a5)

	move.l d3,a0
	.word _DisposeHandle
	move.w d0,G_RECORD + R_DISPOSE(a5)

write_it:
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

template:	.byte 10
	.ascii "Remove ^0!"
shortstr:	.byte 2
	.ascii "xy"
marker:		.ascii "^0"
diskname:	.ascii "Disk"
result_name:	.byte 17
	.ascii "STRHANDLE1.result"

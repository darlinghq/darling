| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the macbin1 fixture: main. A program started from a MacBinary file asks for its own file's information and forks, reads a
| file beside it, and adds a resource to itself if it is not there yet. Writes the record to "MACBIN1.result" in the default directory.
	.include "macbin1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	bsr clear_pb
	move.l #CurApName,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _HGetFileInfo
	move.w d0,G_RECORD + R_INFO(a5)
	move.l G_PB + IO_FLFNDRINFO(a5),G_RECORD + R_TYPE(a5)
	move.l G_PB + IO_FLFNDRINFO + 4(a5),G_RECORD + R_CREATOR(a5)
	move.l G_PB + IO_FLLGLEN(a5),G_RECORD + R_DLEN(a5)
	move.l G_PB + IO_FLRLGLEN(a5),G_RECORD + R_RLEN(a5)

	| the data fork of the program's file, past its start
	move.l #CurApName,d3
	moveq #4,d4
	lea G_RECORD + R_DATA(a5),a2
	move.w #_HOpen,d5
	bsr read4
	move.w d0,G_RECORD + R_DERR(a5)
	| its resource fork
	move.l #CurApName,d3
	moveq #0,d4
	lea G_RECORD + R_RDATA(a5),a2
	move.w #_HOpenRF,d5
	bsr read4
	move.w d0,G_RECORD + R_RERR(a5)
	| the file beside it
	lea beside_name(pc),a0
	move.l a0,d3
	moveq #0,d4
	lea G_RECORD + R_BDATA(a5),a2
	move.w #_HOpen,d5
	bsr read4
	move.w d0,G_RECORD + R_BERR(a5)

	| the program's own resource file
	clr.l -(sp)
	move.l #0x53545220,-(sp)	| STR 
	move.w #200,-(sp)
	.word _Get1Resource
	move.l (sp)+,d0
	beq 2f
	move.w #1,G_RECORD + R_HAD(a5)
	bra 3f
2:	moveq #4,d0
	.word _NewHandle
	move.l a0,d6
	move.l (a0),a1
	move.l #0x036F6E65,(a1)		| "\003one"
	move.l d6,-(sp)
	move.l #0x53545220,-(sp)
	move.w #200,-(sp)
	pea empty_name(pc)
	.word _AddResource
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_AERR(a5)
	bne 3f
	clr.w -(sp)
	.word _CurResFile
	.word _UpdateResFile
	clr.w -(sp)
	.word _ResError
	move.w (sp)+,G_RECORD + R_AERR(a5)
3:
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

| Opens the file named d3 with the trap d5 (_HOpen or _HOpenRF), reads 4 bytes at d4 into (a2), closes it; d0 the first error
read4:
	bsr clear_pb
	move.l d3,G_PB + IO_NAMEPTR(a5)
	move.b #FS_RD_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	cmp.w #_HOpenRF,d5
	beq 1f
	.word _HOpen
	bra 2f
1:	.word _HOpenRF
2:	tst.w d0
	bne 3f
	move.l a2,G_PB + IO_BUFFER(a5)
	moveq #4,d0
	move.l d0,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_START,G_PB + IO_POSMODE(a5)
	move.l d4,G_PB + IO_POSOFFSET(a5)
	lea G_PB(a5),a0
	.word _Read
	move.w d0,d6
	lea G_PB(a5),a0
	.word _Close
	move.w d6,d0
3:	rts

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
beside_name:	.byte 6
	.ascii "beside"
	.byte 0
empty_name:	.byte 0, 0
result_name:	.byte 14
	.ascii "MACBIN1.result"

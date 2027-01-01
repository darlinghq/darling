| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the floppy1 fixture: makes the calls of the table below to the Disk Driver (Inside Macintosh volume II, "The Disk Driver") and
| the File Manager, writes a record of what each gave to the file "FLOPPY1.result" and calls _ExitToShell. check_result.py has the answers.
	.include "floppy1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	bsr clear_pb
	lea G_PB(a5),a0
	.word _GetVol
	move.w G_PB + IO_VREFNUM(a5),G_VOLUME(a5)
	lea calls(pc),a4
	lea G_RECORDS(a5),a3
next:	move.w (a4)+,d7			| kind
	bmi done
	bsr clear_pb
	lea G_BUFFER(a5),a0
	move.w #BUFFER_SIZE / 4 - 1,d0
1:	move.l #0xEEEEEEEE,(a0)+
	dbra d0,1b
	lea LM_FILE_TAGS,a0
	move.l #0xEEEEEEEE,(a0)+
	move.l #0xEEEEEEEE,(a0)+
	move.l #0xEEEEEEEE,(a0)
	lea G_PB(a5),a0
	move.w (a4)+,IO_VREFNUM(a0)	| drive
	move.w #SONY_REFNUM,IO_REFNUM(a0)
	move.w (a4)+,d5			| csCode or ioPosMode
	move.l (a4)+,d4			| csParam or ioPosOffset
	move.l (a4)+,d6			| ioReqCount
	move.w kinds(pc,d7.w),d0
	jmp kinds(pc,d0.w)
kinds:	.word do_read - kinds, do_write - kinds, do_control - kinds, do_status - kinds, do_open - kinds
	.word do_close - kinds, do_mount - kinds, do_vinfo - kinds, do_direct - kinds
	.word do_queue - kinds, do_setvol - kinds

do_read:
	bsr set_transfer
	.word _Read
	bra record
do_write:
	bsr set_transfer
	.word _Write
	bra record
do_direct:				| the prime routine itself, found through the unit table
	bsr set_transfer
	move.w #_Read,IO_TRAP(a0)
	move.l LM_UTABLE_BASE,a1
	move.l SONY_UNIT * 4(a1),a1	| the handle of the DCE
	move.l (a1),a1
	move.l (a1),a2			| dCtlDriver
	move.w 10(a2),d0		| drvrPrime
	jsr (a2,d0.w)
	bra record
do_control:
	move.w d5,CS_CODE(a0)
	move.l d4,CS_PARAM(a0)
	cmp.w #8,d5			| SetTagBuffer: csParam other than 0 stands for the tag buffer
	bne 1f
	tst.l d4
	beq 1f
	lea G_TAGS(a5),a1
	move.l a1,CS_PARAM(a0)
1:	.word _Control
	bra record
do_status:
	move.w d5,CS_CODE(a0)
	cmp.w #6,d5			| Return Format List: room for four records
	bne 1f
	move.w #4,CS_PARAM(a0)
	lea G_LIST(a5),a1
	move.l a1,CS_PARAM + 2(a0)
1:	.word _Status
	bra record
do_open:
	lea sony(pc),a1
	move.l a1,IO_NAMEPTR(a0)
	clr.w IO_REFNUM(a0)
	.word _Open
	move.w IO_REFNUM + G_PB(a5),CS_PARAM + G_PB(a5)
	bra record
do_close:
	.word _Close
	bra record
do_mount:
	.word _MountVol
	bra record
do_vinfo:
	.word _HGetVInfo
	move.l IO_VDRVINFO + G_PB(a5),CS_PARAM + G_PB(a5)	| ioVDrvInfo and ioVDRefNum
	bra record

do_queue:				| the drive queue element of the drive, from its flag bytes on; the link is not kept
	move.w IO_VREFNUM(a0),d1
	moveq #-1,d0
	lea LM_DRVQHDR + 2,a1
1:	move.l (a1),d2
	beq record
	move.l d2,a1
	cmp.w 6(a1),d1
	bne 1b
	moveq #0,d0
	move.l -4(a1),CS_PARAM(a0)
	move.l 4(a1),CS_PARAM + 4(a0)
	move.l 8(a1),CS_PARAM + 8(a0)
	move.w 12(a1),CS_PARAM + 12(a0)
	bra record
do_setvol:				| drive 0: the default volume at the start
	tst.w IO_VREFNUM(a0)
	bne 1f
	move.w G_VOLUME(a5),IO_VREFNUM(a0)
1:	.word _SetVol
	bra record

set_transfer:
	move.w d5,IO_POSMODE(a0)
	move.l d4,IO_POSOFFSET(a0)
	move.l d6,IO_REQCOUNT(a0)
	lea G_BUFFER(a5),a1
	move.l a1,IO_BUFFER(a0)
	rts

record:
	move.w d0,R_RESULT(a3)
	lea G_PB(a5),a0
	move.l IO_ACTCOUNT(a0),R_ACTUAL(a3)
	move.l IO_POSOFFSET(a0),R_POSITION(a3)
	lea G_BUFFER(a5),a1
	move.l (a1),R_FIRST(a3)
	add.l d6,a1
	move.l -512(a1),R_LAST(a3)
	move.l LM_FILE_TAGS,R_TAGS(a3)
	lea CS_PARAM(a0),a1
	cmp.w #K_READ,d7		| a read gives the program's tag buffer: the first long of each of its three parts
	bne 1f
	move.l G_TAGS(a5),(a1)
	move.l G_TAGS + 12(a5),4(a1)
	move.l G_TAGS + 24(a5),8(a1)
	bra 2f
1:	cmp.w #K_STATUS,d7		| Return Format List: the number of records, then two of them
	bne 2f
	cmp.w #6,d5
	bne 2f
	move.l G_LIST(a5),2(a1)
	move.l G_LIST + 4(a5),6(a1)
	move.l G_LIST + 8(a5),10(a1)
	move.l G_LIST + 12(a5),14(a1)
2:	lea R_PARAM(a3),a2
	moveq #22 / 2 - 1,d0
3:	move.w (a1)+,(a2)+
	dbra d0,3b
	lea RECORD_SIZE(a3),a3
	bra next

done:	bsr write_result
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
	lea G_RECORDS(a5),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	sub.l a0,a3
	move.l a3,G_PB + IO_REQCOUNT(a5)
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
| kind, drive, csCode or ioPosMode, csParam or ioPosOffset, ioReqCount: in the order of the answers in check_result.py
	.macro call kind, drive, code=0, param=0, count=512
	.word \kind, \drive, \code
	.long \param, \count
	.endm
calls:
	call K_OPEN, 0
	call K_CONTROL, 0, 8, 1			| the program's tag buffer
	call K_READ, 1, 1, 48 * 512, 1536	| three good blocks
	call K_READ, 1, 0			| the next one, at the mark
	call K_READ, 1, 3, -1024		| back from the mark
	call K_CONTROL, 0, 8, 0			| no tag buffer
	call K_READ, 1, 1, 97 * 512		| a bad data checksum
	call K_READ, 1, 1, 98 * 512		| a missing sector
	call K_READ, 1, 1, 99 * 512		| two copies, read twice
	call K_READ, 1, 1, 99 * 512
	call K_READ, 1, 1, 101 * 512		| an address field without data
	call K_READ, 1, 1, 102 * 512		| a bad copy and a good one
	call K_READ, 1, 1, 96 * 512, 1536	| a good block, a bad one and a missing one
	call K_READ, 1, 1, 120 * 512		| nothing recorded
	call K_READ, 1, 1, 144 * 512		| another track's addresses
	call K_READ, 1, 1, 172 * 512		| a damaged address field
	call K_READ, 1, 1, 1600 * 512		| past the end
	call K_READ, 1, 1, 1599 * 512
	call K_READ, 1, 1, 0, 100		| not a multiple of 512
	call K_READ, 3, 1, 0			| no such drive
	call K_WRITE, 1, 1, 0
	call K_STATUS, 1, 8
	call K_STATUS, 1, 6
	call K_CONTROL, 1, 1			| KillIO
	call K_CONTROL, 1, 5			| Verify Disk
	call K_CONTROL, 1, 6			| Format Disk
	call K_CONTROL, 1, 23			| Return Drive Info
	call K_CONTROL, 1, 99
	call K_CLOSE, 0
	call K_DIRECT, 1, 1, 50 * 512
	call K_READ, 2, 1, 40 * 512		| the 1440K disk
	call K_CONTROL, 2, 5
	call K_STATUS, 2, 8
	call K_MOUNT, 1
	call K_MOUNT, 3
	call K_VINFO, 1
	call K_VINFO, 2
	call K_QUEUE, 1
	call K_QUEUE, 2
	call K_QUEUE, 3
	call K_SETVOL, 1			| a drive number names its volume
	call K_VINFO, 0
	call K_SETVOL, 0
	call K_CONTROL, 2, 7			| Eject
	call K_READ, 2, 1, 40 * 512
	call K_READ, 1, 1, 48 * 512
	.word -1

result_name:	.byte 14
	.ascii "FLOPPY1.result"
sony:	.byte 5
	.ascii ".Sony"
	.even

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the Device Manager fixture devmgr3. It installs two drivers of its own with _DrvrInstall (one whose dCtlDriver is a
| handle, one a pointer), opens, calls, closes and removes them, and writes each result to the file "DEVMGR3.result" (Inside
| Macintosh: Devices, Device Manager).
	.include "devmgr3.inc"
	.text
seg1_start:
	.word 0, 1

| stores a word as the next result
	.macro PUT src
	move.w \src,(a3)+
	addq.w #1,G_RECORD + R_COUNT(a5)
	.endm
| stores 1 when the Z flag is set, else 0
	.macro PUT_EQ
	seq d0
	and.w #1,d0
	PUT d0
	.endm
	.macro TRAP_D0 trap, value
	move.l #\value,d0
	.word \trap
	PUT d0
	.endm
| a parameter block call for the reference number; the result in D0
	.macro PB trap, refnum, code
	bsr clear_pb
	move.w #\refnum,G_PB + IO_REFNUM(a5)
	move.w #\code,G_PB + IO_CSCODE(a5)
	lea G_PB(a5),a0
	.word \trap
	.endm
| A2 = the DCE of the unit
	.macro DCE unit
	move.l UTABLE_BASE,a0
	move.l 4 * \unit(a0),a0
	move.l (a0),a2
	.endm

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 2 - 1,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	lea G_RECORD + R_WORDS(a5),a3

	pea G_QD_THEPORT(a5)
	.word _InitGraf

	lea driver(pc),a0
	TRAP_D0 _DrvrInstall, -49
	TRAP_D0 _DrvrInstall, 5
	TRAP_D0 _DrvrRemove, -41
	lea driver(pc),a0
	TRAP_D0 _DrvrInstall, -41
	move.l UTABLE_BASE,a0
	tst.l 4 * 40(a0)
	sne d0
	and.w #1,d0
	PUT d0
	DCE 40
	PUT DCTL_REFNUM(a2)
	PUT DCTL_FLAGS(a2)
	tst.l DCTL_DRIVER(a2)
	PUT_EQ
	PB _PBStatusSync, -41, 100
	PUT d0

	| the driver in a locked handle: dCtlDriver and the flags are the program's to set
	move.l #driver_end - driver,d0
	.word _NewHandle
	move.l a0,a4
	.word _HLock
	move.l (a4),a1
	lea driver(pc),a0
	move.l #driver_end - driver,d0
	.word _BlockMove
	DCE 40
	move.l a4,DCTL_DRIVER(a2)
	move.l (a4),a0
	move.w (a0),d0
	or.w d0,DCTL_FLAGS(a2)

	bsr open_driver
	PUT d0
	PUT G_PB + IO_REFNUM(a5)
	DCE 40
	btst #5,DCTL_FLAGS + 1(a2)
	sne d0
	and.w #1,d0
	PUT d0
	PB _PBStatusSync, -41, 100
	PUT d0
	PUT G_PB + IO_CSPARAM(a5)
	TRAP_D0 _DrvrRemove, -41
	PB _PBCloseSync, -41, 0
	PUT d0
	move.l UTABLE_BASE,a0
	tst.l 4 * 40(a0)
	sne d0
	and.w #1,d0
	PUT d0
	DCE 40
	btst #5,DCTL_FLAGS + 1(a2)
	PUT_EQ
	cmp.l DCTL_DRIVER(a2),a4
	PUT_EQ
	PB _PBStatusSync, -41, 100
	PUT d0
	TRAP_D0 _DrvrRemove, -41
	move.l UTABLE_BASE,a0
	tst.l 4 * 40(a0)
	PUT_EQ

	| the driver at a pointer: dRAMBased cleared
	lea driver(pc),a0
	TRAP_D0 _DrvrInstallReserveMem, -42
	move.l #driver_end - driver,d0
	.word _NewPtr
	move.l a0,a4
	move.l a0,a1
	lea driver(pc),a0
	move.l #driver_end - driver,d0
	.word _BlockMove
	DCE 41
	move.l a4,DCTL_DRIVER(a2)
	move.w (a4),DCTL_FLAGS(a2)
	bsr open_driver
	PUT d0
	PUT G_PB + IO_REFNUM(a5)
	PB _PBStatusSync, -42, 100
	PUT G_PB + IO_CSPARAM(a5)
	PB _PBCloseSync, -42, 0
	PUT d0
	TRAP_D0 _DrvrRemove, -42

	bsr write_result
	.word _ExitToShell

open_driver:
	bsr clear_pb
	lea driver_name(pc),a0
	move.l a0,G_PB + IO_NAMEPTR(a5)
	lea G_PB(a5),a0
	.word _PBOpenSync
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
result_name:	.byte 14
	.ascii "DEVMGR3.result"
| the name as the program asks for it; the driver's own differs in case
driver_name:	.byte 8
	.ascii ".testdrv"

| the driver: dNeedLock and dStatEnable, the five entry points, the name
	.even
driver:	.word 0x4800, 0, 0, 0
	.word drv_ok - driver, drv_ok - driver, drv_ok - driver, drv_status - driver, drv_ok - driver
	.byte 8
	.ascii ".TestDrv"
	.even
drv_status:
	move.w #0x1234,IO_CSPARAM(a0)
drv_ok:	moveq #0,d0
	rts
driver_end:

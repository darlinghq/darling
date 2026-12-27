| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| CODE 1 of the low-memory fixture. It reads and writes RAM above the system's globals, where a classic Mac has nothing in particular,
| and has PBGetVol put the volume name there. It ends with ExitToShell, or with SysError and the number of the check that failed.
	.text
	.word 0, 1
	| check ADDRESS: the long there is 0, and keeps what is stored
	.macro check address, number
	moveq #\number,d0
	movea.l #\address,a0
	tst.l (a0)
	bne fail
	move.l #0x12345678,(a0)
	cmpi.l #0x12345678,(a0)
	bne fail
	.endm
	check 0x00010000, 1
	check 0x000C0000, 2
	check 0x00EFFFFC, 3
	| PBGetVol, synchronous, with ioNamePtr = 0x0026000A: a pointer that a program never initialized
	lea -64(sp),sp
	move.l sp,a0
	moveq #31,d0
1:	clr.w (a0)+
	dbra d0,1b
	move.l sp,a0
	move.l #0x0026000A,18(a0)
	.word 0xA014
	move.w d0,d1
	moveq #4,d0
	tst.w d1
	bne fail
	moveq #5,d0
	tst.b 0x0026000A
	beq fail
	.word 0xA9F4
fail:	.word 0xA9C9

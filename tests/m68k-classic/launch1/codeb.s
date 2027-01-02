| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of launch1b, the application that launch1 starts: appends the four bytes LNB1 to the file LAUNCH1B.result in the default directory
| (made if it is not there), then _ExitToShell.
	.include "launch1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	bsr clear_pb
	bsr set_name
	lea G_PB(a5),a0
	.word _HCreate
	bsr clear_pb
	bsr set_name
	move.b #FS_WR_PERM,G_PB + IO_PERMSSN(a5)
	lea G_PB(a5),a0
	.word _HOpen
	tst.w d0
	bne finish
	lea magic(pc),a0
	move.l a0,G_PB + IO_BUFFER(a5)
	move.l #4,G_PB + IO_REQCOUNT(a5)
	move.w #FS_FROM_LEOF,G_PB + IO_POSMODE(a5)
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

magic:		.ascii "LNB1"
result_name:	.byte 15
	.ascii "LAUNCH1B.result"

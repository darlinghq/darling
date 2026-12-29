| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menusize1 fixture: CalcMenuSize on a copy of 'MENU' 128 (made with HandToHand, so no menu of the Menu Manager's) and the size of the
| menu that GetMenu makes of the same resource. Writes the result record to "MENUSIZE1.result" and calls _ExitToShell.
	.include "menusize1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	clr.l -(sp)
	move.l #0x4D454E55,-(sp)		| 'MENU'
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	.word _HandToHand
	move.w d0,G_RECORD + R_RESULT(a5)
	move.l a0,a3
	move.l a3,-(sp)
	.word _CalcMenuSize
	move.l (a3),a0
	move.l 2(a0),G_RECORD + R_COPY(a5)

	move.l a3,a0				| the same with the record purgeable: the Menu Manager's own allocations may purge it
	.word _HPurge
	move.l (a3),d0
	beq 1f
	move.l d0,a0
	clr.l 2(a0)
	move.l a3,-(sp)
	.word _CalcMenuSize
	move.l (a3),d0
	beq 1f
	move.l d0,a0
	move.l 2(a0),G_RECORD + R_PURGEABLE(a5)
1:
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetMenu
	move.l (sp)+,a3
	move.l a3,-(sp)
	.word _CalcMenuSize
	move.l (a3),a0
	move.l 2(a0),G_RECORD + R_MENU(a5)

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
result_name:	.byte 16
	.ascii "MENUSIZE1.result"
	.even

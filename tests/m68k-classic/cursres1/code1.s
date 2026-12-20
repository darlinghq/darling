| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1: verifies that GetCursor is GetResource('CURS', id), including Resource Manager error state and unconverted bytes.
	.include "cursres1.inc"
	.text
seg1_start:
	.word 0, 1

main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	| GetCursor(128), then preserve ResErr and the resource bytes visible to 68K code.
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetCursor
	move.l (sp)+,a0
	move.l a0,G_RECORD + R_CURSOR_H(a5)
	move.w LM_ResErr,G_RECORD + R_CURSOR_ERR(a5)
	move.l a0,d0
	beq 2f
	move.l (a0),a0
	move.w (a0),G_RECORD + R_FIRST_WORD(a5)
	move.w 64(a0),G_RECORD + R_HOT_V(a5)
	move.w 66(a0),G_RECORD + R_HOT_H(a5)
2:
	| GetResource('CURS', 128) must return the same resource handle.
	clr.l -(sp)
	move.l #0x43555253,-(sp)
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l a0,G_RECORD + R_RESOURCE_H(a5)
	move.w LM_ResErr,G_RECORD + R_RESOURCE_ERR(a5)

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
result_name:	.byte 11
	.ascii "CUR1.result"

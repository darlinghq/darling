| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the lmq1 fixture: main. Records the VBLQueue and EventQueue heads and tails and the longs at addresses 0 and 4. Writes the 32-byte result record to the file "LMQ1.result" in the default
| directory, then _ExitToShell.
	.include "lmq1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)
	move.l 0x162,G_RECORD + R_VBL_HEAD(a5)
	move.l 0x166,G_RECORD + R_VBL_TAIL(a5)
	move.l 0x14C,G_RECORD + R_EVT_HEAD(a5)
	move.l 0x30A,G_RECORD + R_DRV_HEAD(a5)
	move.l 0x0,G_RECORD + R_VEC0(a5)
	move.l 0x4,G_RECORD + R_VEC1(a5)

	| what a program finds through the long at address 0
	move.l 0x0,a1
	move.l (a1),G_RECORD + R_SPARE(a5)
	move.l 0x14C,a0			| the empty event queue's head, read as an element: its link is its first long
	moveq #0,d0
1:	move.l (a0),a0
	addq.l #1,d0
	cmp.w #8,d0
	beq 2f
	move.l a0,d1
	bne 1b
2:	move.l d0,G_RECORD + R_WALK(a5)
	bsr sum_vectors
	move.l d0,G_VECTORS(a5)
	move.l 0x0,a1			| 64 KiB of writes through NIL
	move.w #NIL_BYTES / 4 - 1,d0
3:	move.l #0x41414141,(a1)+
	dbra d0,3b
	move.l 0x0,a1
	move.l #0x12345678,0x64(a1)
	move.l 0x64(a1),G_RECORD + R_LONG(a5)
	move.b #0x5A,0x64(a1)
	move.b 0x64(a1),G_RECORD + R_BYTE + 3(a5)
	bsr sum_vectors
	sub.l G_VECTORS(a5),d0
	move.l d0,G_RECORD + R_VECTORS(a5)
	move.l 0x162,d0
	sub.l G_RECORD + R_VBL_HEAD(a5),d0
	or.l 0x14C,d0
	move.l d0,G_RECORD + R_HEADS(a5)
	move.l 0x0,d7
	move.l #OWN_VALUE,0x0		| the program's own value stays
	clr.l -(sp)
	.word _TickCount
	addq.l #4,sp
	move.l 0x0,G_RECORD + R_OWN(a5)
	move.l d7,0x0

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

| the sum of the vectors 2 to 63 in d0
sum_vectors:
	moveq #0,d0
	move.w #0x8,a0
	moveq #(0x100 - 0x8) / 4 - 1,d1
1:	add.l (a0)+,d0
	dbra d1,1b
	rts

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
	.ascii "LMQ1.result"

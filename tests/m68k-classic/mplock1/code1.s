| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the mplock1 fixture: main. The master pointer's high byte holds the flags in a 24-bit zone (Inside Macintosh: Memory, "Address
| Mode"); a program may set the lock bit, bit 7, in it directly. Writes the 32-byte result record to "MPL1.result", then _ExitToShell.
	.include "mplock1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #0x4D504C31,G_RECORD + R_MAGIC(a5)
	moveq #0,d6			| the writer, 0 to 3
writer:
	cmp.w #3,d6
	bne 3f
	moveq #69,d4			| 70 handles: the next master pointer is in a second block of them
2:	moveq #0,d0
	.word _NewHandle
	dbra d4,2b
3:	bsr compact
	moveq #64,d0
	.word _NewHandle
	move.l a0,a3			| the block below, disposed of to leave a hole
	moveq #64,d0
	.word _NewHandle
	move.l a0,a2			| the block under test
	move.l (a2),d5
	and.l #0x00FFFFFF,d5		| where it is
	cmp.w #1,d6
	beq stores
	cmp.w #2,d6
	beq copy
	bset #7,(a2)
	bra locked
stores:	moveq #99,d4
4:	move.b #0x80,(a2)
	dbra d4,4b
	bra locked
copy:	move.l (a2),d0
	or.l #0x80000000,d0
	move.l d0,G_TEMP(a5)
	lea G_TEMP(a5),a0
	move.l a2,a1
	moveq #4,d0
	.word _BlockMove
locked:	move.l a3,a0
	.word _DisposeHandle
	bsr compact
	move.w d6,d3
	add.w d3,d3			| bit 2n
	move.l (a2),d0
	and.l #0x00FFFFFF,d0
	cmp.l d5,d0
	bne 5f
	bsr setbit
5:	bclr #7,(a2)
	bsr compact
	move.l (a2),d0
	move.l d0,d2
	rol.l #8,d2
	and.l #0xFF,d2
	move.l d2,G_RECORD + R_HIGH(a5)
	and.l #0x00FFFFFF,d0
	cmp.l d5,d0
	beq 6f
	addq.w #1,d3
	bsr setbit
6:	move.l a2,a0
	.word _DisposeHandle
	addq.w #1,d6
	cmp.w #4,d6
	blt writer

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

compact:
	move.l #0x00700000,d0
	.word _CompactMem
	rts

setbit:
	move.l G_RECORD + R_BITS(a5),d0
	bset d3,d0
	move.l d0,G_RECORD + R_BITS(a5)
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

result_name:	.byte 11
	.ascii "MPL1.result"

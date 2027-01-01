| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the segment-placement fixture: main. Makes a nonrelocatable block, then calls the routine of segment 2, so that _LoadSeg
| loads that segment while the block is the last one in the zone, then grows the block with SetPtrSize. The segment comes in unlocked,
| so the Segment Manager moves it toward the top of the heap with MoveHHi before it locks it (Inside Macintosh: Processes, Segment
| Manager, "Loading Code Segments"); the room above the block stays free and SetPtrSize can grow it there. Writes the result record to
| the file "SEGHI1.result" in the default directory, then _ExitToShell.
	.include "seghigh1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	move.l #PTR_BYTES,d0
	.word _NewPtr
	move.l a0,G_RECORD + R_PTR(a5)
	beq write_result

	jsr JT_OFFSET + 8 + 2(a5)	| segment 2's routine: _LoadSeg loads segment 2 now
	move.l d0,G_RECORD + R_SEG(a5)
	move.w #1,G_RECORD + R_RETURNED(a5)

	move.l G_RECORD + R_PTR(a5),a0
	move.l #GROWN_BYTES,d0
	.word _SetPtrSize
	move.w d0,G_RECORD + R_ERR(a5)
	move.l G_RECORD + R_PTR(a5),a0
	.word _GetPtrSize
	move.w d0,G_RECORD + R_SIZE(a5)

write_result:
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
result_name:	.byte 13
	.ascii "SEGHI1.result"

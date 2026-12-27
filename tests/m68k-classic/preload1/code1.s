| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the preload fixture: main. Makes a nonrelocatable block, then asks for a resource whose attributes are resPreload and
| resLocked, then grows the block with SetPtrSize. A preloaded resource was read into the heap when the application's resource file was
| opened, before the program ran (Inside Macintosh: More Macintosh Toolbox, Resource Manager), so it is not in the room above the block
| and SetPtrSize can grow the block there. Writes the result record to the file "PRELD1.result" in the default directory, then
| _ExitToShell.
	.include "preload1.inc"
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

	subq.l #4,sp
	move.l #RES_TYPE,-(sp)
	move.w #RES_ID,-(sp)
	.word _GetResource
	move.l (sp)+,d0
	beq 2f
	move.l d0,a0
	move.l (a0),G_RECORD + R_RES(a5)
	move.w #1,G_RECORD + R_GOT(a5)
2:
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
	.ascii "PRELD1.result"

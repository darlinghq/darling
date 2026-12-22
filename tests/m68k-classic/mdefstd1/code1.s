| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the standard menu definition fixture. Looks at menuProc of the records of standard menus, calls the procedure behind it, and
| disposes of a menu with DisposeHandle. Writes the result record to the file "MDFS1.result" and calls _ExitToShell.
	.include "mdefstd1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	lea G_RECORD(a5),a0
	moveq #RECORD_SIZE / 4 - 1,d0
1:	clr.l (a0)+
	dbra d0,1b
	move.l #RECORD_MAGIC,G_RECORD + R_MAGIC(a5)

	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus
	.word _TEInit
	clr.l -(sp)
	.word _InitDialogs

	clr.l -(sp)
	move.w #129,-(sp)
	pea edit(pc)
	.word _NewMenu
	move.l (sp)+,G_NEW(a5)
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetRMenu
	move.l (sp)+,G_GET(a5)
	move.l G_NEW(a5),d0
	beq done
	move.l G_GET(a5),d0
	beq done

	move.l G_NEW(a5),a0
	move.l (a0),a0
	move.l 6(a0),d3			| menuProc
	beq 2f
	move.w #1,G_RECORD + R_NEW(a5)
2:	move.l G_GET(a5),a0
	move.l (a0),a0
	move.l 6(a0),d4
	beq 7f
	move.w #1,G_RECORD + R_GET(a5)
	cmp.l d3,d4
	bne 3f
	move.w #1,G_RECORD + R_SAME(a5)
3:	clr.l -(sp)
	move.l #RES_MDEF,-(sp)
	clr.w -(sp)
	.word _GetResource
	cmp.l (sp)+,d4
	bne 4f
	move.w #1,G_RECORD + R_RES(a5)
4:
	| PROCEDURE MyMenu (message: INTEGER; theMenu: MenuHandle; VAR menuRect: Rect; hitPt: Point; VAR whichItem: INTEGER)
	move.l sp,d5
	move.w #2,-(sp)			| mSizeMsg
	move.l G_GET(a5),-(sp)
	pea G_RECT(a5)
	clr.l -(sp)
	pea G_ITEM(a5)
	move.l d4,a0
	move.l (a0),a0
	jsr (a0)
	cmp.l sp,d5
	bne done
	move.w #1,G_RECORD + R_STACK(a5)

7:	clr.w -(sp)
	move.l G_GET(a5),-(sp)
	.word _CountMItems
	move.w (sp)+,G_RECORD + R_ITEMS(a5)

	| a menu disposed of as a handle, then a handle of the program's own
	clr.l -(sp)
	move.w #130,-(sp)
	pea sub(pc)
	.word _NewMenu
	move.l (sp)+,G_GONE(a5)
	move.l G_GONE(a5),a0
	.word _DisposeHandle
	move.l #BLOCK_SIZE,d0
	.word _NewHandle
	move.l a0,G_BLOCK(a5)
	beq done
	move.l (a0),a0
	move.w #BLOCK_SIZE - 1,d0
5:	move.b #0xA5,(a0)+
	dbra d0,5b
	move.l G_NEW(a5),-(sp)		| menu calls, which bring the records up to date
	clr.w -(sp)
	.word _InsertMenu
	move.w #129,-(sp)
	.word _DeleteMenu
	move.l G_BLOCK(a5),a0
	move.l (a0),a0
	move.w #BLOCK_SIZE - 1,d0
6:	cmp.b #0xA5,(a0)+
	bne done
	dbra d0,6b
	move.w #1,G_RECORD + R_BLOCK(a5)
done:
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
edit:		.byte 4
	.ascii "Edit"
	.even
sub:		.byte 3
	.ascii "Sub"
	.even
result_name:	.byte 12
	.ascii "MDFS1.result"

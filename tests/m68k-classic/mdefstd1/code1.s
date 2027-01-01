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

	| the draw and the choose messages, in a window of our own
	clr.l -(sp)
	clr.l -(sp)			| wStorage
	move.l #0x00640064,G_BOUNDS(a5)	| top 100, left 100
	move.l #0x00DC012C,G_BOUNDS+4(a5)	| bottom 220, right 300
	pea G_BOUNDS(a5)
	pea edit(pc)
	move.w #0x0100,-(sp)		| visible
	move.w #2,-(sp)			| plainDBox
	move.l #-1,-(sp)		| in front
	clr.w -(sp)
	clr.l -(sp)
	.word _NewWindow
	move.l (sp)+,G_WINDOW(a5)
	beq 7f
	move.l G_WINDOW(a5),-(sp)
	.word _SetPort
	clr.l G_RECT(a5)		| top 0, left 0
	move.l #0x001000C8,G_RECT+4(a5)	| bottom 16, right 200: the one item
	pea G_RECT(a5)
	.word _EraseRect
	move.w #0,d6			| mDrawMsg
	moveq #0,d7
	bsr call_mdef
	moveq #0,d5			| v
1:	moveq #14,d6			| h
2:	clr.w -(sp)
	move.w d6,-(sp)
	move.w d5,-(sp)
	.word _GetPixel
	tst.b (sp)+
	beq 3f
	move.w #1,G_RECORD + R_DRAW(a5)
3:	addq.w #1,d6
	cmp.w #60,d6
	blt 2b
	addq.w #1,d5
	cmp.w #16,d5
	blt 1b
	clr.w G_ITEM(a5)
	move.w #1,d6			| mChooseMsg
	move.l #0x00080014,d7		| v 8, h 20
	bsr call_mdef
	move.w G_ITEM(a5),G_RECORD + R_CHOOSE(a5)
	move.l #0x00500014,d7		| v 80, below the menu
	bsr call_mdef
	move.w G_ITEM(a5),G_RECORD + R_OUTSIDE(a5)
	move.l G_GET(a5),-(sp)
	move.w #1,-(sp)
	.word _DisableItem
	clr.w G_ITEM(a5)
	move.l #0x00080014,d7
	bsr call_mdef
	move.w G_ITEM(a5),G_RECORD + R_DISABLED(a5)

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
	| a menu whose definition is our own code, which disposes of another menu while it sizes this one
	lea own_mdef(pc),a0
	moveq #own_mdef_end - own_mdef,d0
	.word 0xA9E3			| _PtrToHand
	tst.w d0
	bne 8f
	move.l a0,G_OWN(a5)
	move.l G_GET(a5),a1
	move.l (a1),a1
	move.l 6(a1),d4
	move.l a0,6(a1)			| menuProc
	move.l G_GET(a5),-(sp)
	.word _CalcMenuSize
	move.l G_GET(a5),a1
	move.l (a1),a1
	move.l d4,6(a1)
	clr.w -(sp)
	move.l G_GET(a5),-(sp)
	.word _CountMItems
	cmp.w #1,(sp)+
	bne 8f
	move.w #1,G_RECORD + R_GONE(a5)
8:
	| a definition of our own that passes every message on to the standard one (d4) and makes the menu 7 wider when it sizes it
	move.l G_GET(a5),-(sp)
	.word _CalcMenuSize
	move.l G_GET(a5),a1
	move.l (a1),a1
	move.l 2(a1),G_SIZE(a5)		| menuWidth, menuHeight
	lea pass_mdef(pc),a0
	moveq #pass_mdef_end - pass_mdef,d0
	.word 0xA9E3			| _PtrToHand
	tst.w d0
	bne 9f
	move.l d4,G_STD(a5)
	clr.w G_CALLS(a5)
	move.l G_GET(a5),a1
	move.l (a1),a1
	move.l a0,6(a1)			| menuProc
	move.l G_GET(a5),-(sp)
	.word _CalcMenuSize
	move.l G_GET(a5),a1
	move.l (a1),a1
	move.l d4,6(a1)
	move.w G_CALLS(a5),G_RECORD + R_CALLS(a5)
	move.l 2(a1),d0
	sub.l #7 << 16,d0
	cmp.l G_SIZE(a5),d0
	bne 9f
	tst.w G_SIZE(a5)
	beq 9f
	move.w #1,G_RECORD + R_PASS(a5)
9:
	bsr write_result
	.word _ExitToShell

| the definition: DisposeMenu(G_NEW), then pop the 18 bytes of parameters
own_mdef:
	move.l G_NEW(a5),-(sp)
	.word 0xA932			| _DisposeMenu
	move.l (sp)+,a0
	lea 18(sp),sp
	jmp (a0)
own_mdef_end:

| the definition that passes on: the standard one gets the same five parameters; menuWidth grows after mSizeMsg
pass_mdef:
	addq.w #1,G_CALLS(a5)
	move.w 20(sp),-(sp)		| message
	move.l 18(sp),-(sp)		| theMenu
	move.l 18(sp),-(sp)		| menuRect
	move.l 18(sp),-(sp)		| hitPt
	move.l 18(sp),-(sp)		| whichItem
	move.l G_STD(a5),a0
	move.l (a0),a0
	jsr (a0)
	cmp.w #2,20(sp)			| mSizeMsg
	bne 1f
	move.l 16(sp),a0
	move.l (a0),a0
	addq.w #7,2(a0)
1:	move.l (sp)+,a0
	lea 18(sp),sp
	jmp (a0)
pass_mdef_end:

| MyMenu(d6, the GetMenu menu, G_RECT, d7, G_ITEM) through menuProc (d4)
call_mdef:
	move.w d6,-(sp)
	move.l G_GET(a5),-(sp)
	pea G_RECT(a5)
	move.l d7,-(sp)
	pea G_ITEM(a5)
	move.l d4,a0
	move.l (a0),a0
	jsr (a0)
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
edit:		.byte 4
	.ascii "Edit"
	.even
sub:		.byte 3
	.ascii "Sub"
	.even
result_name:	.byte 12
	.ascii "MDFS1.result"

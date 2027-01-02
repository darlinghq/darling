| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2027 Lubos Dolezel
| 'CODE' 1 of the fontlist1 fixture: a font menu made with AddResMenu, as a program makes it (Inside Macintosh: Macintosh Toolbox Essentials, "Adding
| Fonts to a Menu"), each item's font number, and a font asked for by name and by number. Writes "FONTLIST1.result" and calls _ExitToShell.
	.include "fontlist1.inc"
	.text
seg1_start:
	.word 0, 1
main:
	pea G_QD_THEPORT(a5)
	.word _InitGraf
	.word _InitFonts
	.word _InitWindows
	.word _InitMenus

	clr.l -(sp)
	move.w #200,-(sp)
	pea menu_title(pc)
	.word _NewMenu
	move.l (sp)+,a3				| a3: the menu
	move.l a3,-(sp)
	move.l #0x464F4E54,-(sp)		| 'FONT'
	.word _AddResMenu
	clr.w -(sp)
	move.l a3,-(sp)
	.word _CountMItems
	moveq #0,d3
	move.w (sp)+,d3				| d3: the number of items

	move.l d3,d0				| a2: the result, d4: its length
	mulu #ENTRY_SIZE,d0
	add.l #HEADER_SIZE,d0
	move.l d0,d4
	.word _NewPtrClear
	move.l a0,a2
	move.l a2,d0
	beq done
	move.l #RESULT_MAGIC,H_MAGIC(a2)
	move.w d3,H_COUNT(a2)

	| the font that 'STR ' 128 names: its number, and the name of that number
	clr.l -(sp)
	move.l #0x53545220,-(sp)		| 'STR '
	move.w #128,-(sp)
	.word _GetResource
	move.l (sp)+,a0
	move.l (a0),a0
	lea G_ASKED(a5),a1
	moveq #0,d0
	move.b (a0),d0
	addq.l #1,d0
	.word _BlockMove
	pea G_ASKED(a5)
	pea G_NUMBER(a5)
	.word _GetFNum
	move.w G_NUMBER(a5),H_NUMBER(a2)
	move.w G_NUMBER(a5),-(sp)
	pea G_NAME(a5)
	.word _GetFName
	lea H_NAME(a2),a1
	bsr copy_name

	lea HEADER_SIZE(a2),a4			| a4: the entry
	moveq #1,d5				| d5: the item
item:	cmp.w d3,d5
	bgt write
	move.l a3,-(sp)
	move.w d5,-(sp)
	pea G_NAME(a5)
	.word _GetItem
	clr.w G_NUMBER(a5)
	pea G_NAME(a5)
	pea G_NUMBER(a5)
	.word _GetFNum
	move.w G_NUMBER(a5),E_NUMBER(a4)
	lea E_NAME(a4),a1
	bsr copy_name
	lea ENTRY_SIZE(a4),a4
	addq.w #1,d5
	bra item

write:	bsr write_result
done:	.word _ExitToShell

copy_name:					| the name in G_NAME, cut to NAME_MAX characters, to a1
	lea G_NAME(a5),a0
	cmp.b #NAME_MAX,(a0)
	bls 1f
	move.b #NAME_MAX,(a0)
1:	moveq #0,d0
	move.b (a0),d0
	addq.l #1,d0
	.word _BlockMove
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
	move.l a2,G_PB + IO_BUFFER(a5)
	move.l d4,G_PB + IO_REQCOUNT(a5)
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
menu_title:	.byte 4
	.ascii "Font"
	.even
result_name:	.byte 16
	.ascii "FONTLIST1.result"
	.even

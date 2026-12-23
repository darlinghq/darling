| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the MenuList fixture. Makes two menus in the menu bar and a submenu, and reads the current menu list through the
| low-memory global MenuList, before and after DeleteMenu. Writes the result record to the file "MLST1.result" and calls _ExitToShell.
	.include "menulist1.inc"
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

	| MenuList is a handle of an empty list
	move.l LM_MenuList,d0
	beq 1f
	move.l d0,a0
	move.l (a0),a0
	tst.w (a0)
	bne 1f
	move.w #1,G_RECORD + R_INIT(a5)
1:
	| File, Edit in the bar, a submenu (beforeID -1)
	clr.l -(sp)
	move.w #128,-(sp)
	pea file(pc)
	.word _NewMenu
	move.l (sp)+,G_FILE(a5)
	clr.l -(sp)
	move.w #129,-(sp)
	pea edit(pc)
	.word _NewMenu
	move.l (sp)+,G_EDIT(a5)
	clr.l -(sp)
	move.w #5,-(sp)
	pea sub(pc)
	.word _NewMenu
	move.l (sp)+,G_SUB(a5)
	move.l G_FILE(a5),-(sp)
	clr.w -(sp)
	.word _InsertMenu
	move.l G_EDIT(a5),-(sp)
	clr.w -(sp)
	.word _InsertMenu
	move.l G_SUB(a5),-(sp)
	move.w #-1,-(sp)
	.word _InsertMenu

	move.l LM_MenuList,d0
	beq done
	move.l d0,a0
	move.l (a0),a2			| the list
	move.w (a2),G_RECORD + R_LAST(a5)
	move.l 6(a2),d0
	cmp.l G_FILE(a5),d0
	bne 2f
	move.w #1,G_RECORD + R_FIRST(a5)
2:	move.l 12(a2),d0
	cmp.l G_EDIT(a5),d0
	bne 3f
	move.w #1,G_RECORD + R_SECOND(a5)
3:	move.w 10(a2),d0		| menuLeft of File
	cmp.w 16(a2),d0
	bge 4f
	move.w 16(a2),d0
	cmp.w 2(a2),d0
	bge 4f
	move.w #1,G_RECORD + R_LEFTS(a5)
4:	move.w (a2),d1			| lastHMenu is behind the last pull-down menu
	lea 6(a2,d1.w),a1
	move.w (a1),G_RECORD + R_HLAST(a5)
	move.l 6(a1),d0			| past lastHMenu (word) and menuTitleSave (long)
	cmp.l G_SUB(a5),d0
	bne 5f
	move.w #1,G_RECORD + R_HMENU(a5)
5:
	move.w #128,-(sp)
	.word _DeleteMenu
	move.l LM_MenuList,a0
	move.l (a0),a2
	move.w (a2),G_RECORD + R_LAST_DEL(a5)
	move.l 6(a2),d0
	cmp.l G_EDIT(a5),d0
	bne done
	move.w #1,G_RECORD + R_FIRST_DEL(a5)
	move.l d0,a0
	move.l (a0),a0
	lea 14(a0),a1
	cmp.l #0x04456469,(a1)+		| "\4Edi"
	bne done
	cmp.b #'t',(a1)
	bne done
	move.w #1,G_RECORD + R_TITLE(a5)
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
file:		.byte 4
	.ascii "File"
	.even
edit:		.byte 4
	.ascii "Edit"
	.even
sub:		.byte 3
	.ascii "Sub"
	.even
result_name:	.byte 12
	.ascii "MLST1.result"

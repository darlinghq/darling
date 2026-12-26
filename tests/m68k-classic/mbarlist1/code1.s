| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CODE' 1 of the menu bar list fixture. Reads the menu list handles of GetNewMBar and GetMenuBar, installs one with SetMenuBar, adds
| the desk accessories to the first menu of the list as a program does, and writes the result record to the file "MBL1.result".
	.include "mbarlist1.inc"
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

	| the list of MBAR 128 (File, Edit)
	clr.l -(sp)
	move.w #128,-(sp)
	.word _GetNewMBar
	move.l (sp)+,d0
	beq done
	move.l d0,G_LIST(a5)
	move.l d0,a0
	move.l (a0),a2
	move.w (a2),G_RECORD + R_LAST(a5)
	move.l 6(a2),d0			| the first record's MenuHandle
	move.l d0,G_FIRST(a5)
	beq 1f
	move.l d0,a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_FIRST_ID(a5)
1:	move.l 12(a2),d0
	beq 2f
	move.l d0,a0
	move.l (a0),a0
	move.w (a0),G_RECORD + R_SECOND_ID(a5)
2:	move.l LM_MenuList,a0		| GetNewMBar does not install the list
	move.l (a0),a0
	tst.w (a0)
	bne 3f
	move.w #1,G_RECORD + R_NOT_YET(a5)
3:
	move.l G_LIST(a5),-(sp)
	.word _SetMenuBar
	move.l LM_MenuList,a0
	move.l (a0),a2
	cmp.w #12,(a2)
	bne 4f
	move.l 6(a2),d0
	cmp.l G_FIRST(a5),d0
	bne 4f
	move.w #1,G_RECORD + R_SET(a5)
4:
	| the desk accessories go to the menu of the first record
	move.l G_FIRST(a5),-(sp)
	move.l #0x44525652,-(sp)	| 'DRVR'
	.word _AddResMenu
	move.w #1,G_RECORD + R_ADDRES(a5)
	.word _DrawMenuBar

	clr.l -(sp)
	.word _GetMenuBar
	move.l (sp)+,d0
	beq done
	move.l d0,G_COPY(a5)
	cmp.l LM_MenuList,d0
	beq 5f
	move.l d0,a0
	move.l (a0),a2
	cmp.w #12,(a2)
	bne 5f
	move.l 6(a2),d0
	cmp.l G_FIRST(a5),d0
	bne 5f
	move.w #1,G_RECORD + R_GET(a5)
5:
	.word _ClearMenuBar
	move.l LM_MenuList,a0
	move.l (a0),a2
	move.w (a2),G_RECORD + R_CLEARED(a5)
	move.l G_COPY(a5),-(sp)
	.word _SetMenuBar
	move.l LM_MenuList,a0
	move.l (a0),a2
	cmp.w #12,(a2)
	bne done
	move.l 12(a2),d0
	beq done
	move.l d0,a0
	move.l (a0),a0
	cmp.w #129,(a0)
	bne done
	move.w #1,G_RECORD + R_RESET(a5)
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
result_name:	.byte 11
	.ascii "MBL1.result"

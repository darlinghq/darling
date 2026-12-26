| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| The 'LDEF' resource 128 of the PowerPC list definition fixture (tests/ppc-cfm/fixture_ldef.h, check_ldef_pef.sh): a list definition function
| (Inside Macintosh: Macintosh Toolbox Essentials, List Manager, "Defining Your Own List"): PROCEDURE MyListDef (lMessage: INTEGER;
| lSelect: BOOLEAN; VAR lRect: Rect; lCell: Cell; lDataOffset, lDataLen: INTEGER; lHandle: ListHandle). It counts its calls in a block of its
| own resource, 4 bytes from its start, where the application reads them: the lInitMsg, lDrawMsg, lCloseMsg and other counts (words), the
| list that lInitMsg came with, then the cell rectangle (VAR lRect) of the first lDrawMsg.
	.text
ldef:
	bra.w start
counters:
	.word 0, 0, 0, 0
	.long 0
	.word 0, 0, 0, 0
start:
	link a6,#0
	lea counters(pc),a0
	move.w 26(a6),d0			| lMessage
	bne 1f
	addq.w #1,(a0)				| lInitMsg
	move.l 8(a6),8(a0)
	bra 9f
1:	cmp.w #1,d0				| lDrawMsg
	bne 2f
	addq.w #1,2(a0)
	cmp.w #1,2(a0)
	bne 9f
	move.l 20(a6),a1			| lRect, a pointer
	move.l (a1),12(a0)
	move.l 4(a1),16(a0)
	bra 9f
2:	cmp.w #3,d0				| lCloseMsg
	bne 3f
	addq.w #1,4(a0)
	bra 9f
3:	addq.w #1,6(a0)
9:	unlk a6
	move.l (sp)+,a0
	add.w #20,sp				| the parameters: 2 + 2 + 4 + 4 + 2 + 2 + 4 bytes
	jmp (a0)

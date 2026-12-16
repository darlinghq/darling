| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'WDEF' 128 of the ppc-cfm window definition fixture (check_wdef_pef.sh): a window definition function (Macintosh Toolbox Essentials,
| Window Manager, "Defining Your Own Windows"), a Pascal function MyWindow(varCode: INTEGER; theWindow: WindowPtr; message: INTEGER;
| param: LONGINT): LONGINT. It counts its messages in 24 bytes of its own resource, at offset 4 (the first four bytes are a branch to the
| code), which the application reads through GetResource: wNew (3) counts and keeps the variation code, wDraw (0), wCalcRgns (2) and
| wDispose (4) count. The counters have the layout of tests/m68k-classic/cdef1/cdef1.inc (CNT_INIT, CNT_VARCODE, CNT_DRAW, CNT_TEST for
| wCalcRgns, CNT_DISPOSE). Every message is answered with 0.
	.include "cdef1.inc"
	.text
wdef:
	bra.w start
counters:
	.space CNT_SIZE
start:
	lea counters(%pc),%a1
	move.w 14(%sp),CNT_VARCODE(%a1)	| the variation code
	move.w 8(%sp),%d0		| the message
	cmp.w #3,%d0
	beq new
	tst.w %d0
	beq draw
	cmp.w #2,%d0
	beq calc
	cmp.w #4,%d0
	beq dispose
	bra done
new:
	addq.w #1,CNT_INIT(%a1)
	bra done
draw:
	addq.w #1,CNT_DRAW(%a1)
	bra done
calc:
	addq.w #1,CNT_TEST(%a1)
	bra done
dispose:
	addq.w #1,CNT_DISPOSE(%a1)
done:
	movea.l (%sp)+,%a0		| the return address
	lea 12(%sp),%sp			| the parameters
	clr.l (%sp)			| the result
	jmp (%a0)

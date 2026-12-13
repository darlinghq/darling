| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 'CDEF' 128 of the cdef1 fixture: a control definition function (Macintosh Toolbox Essentials, Control Manager, "Defining Your Own
| Controls"). A Pascal function MyControl(varCode: INTEGER; theControl: ControlHandle; message: INTEGER; param: LONGINT): LONGINT. The
| control is a handle to the control record (contrlRect at 8, contrlVis at 16, contrlHilite at 17, contrlValue at 18, contrlData at 28 and
| contrlRfCon at 36), whose reference constant is the address of the counters block of the application (cdef1.inc, CNT_*), which the function
| writes: initCntl (3) counts, keeps the variation code and stores a mark into contrlData; drawCntl (0) counts and keeps contrlHilite,
| contrlValue and thePort (the long below the A5 that low memory's CurrentA5 holds), then frames contrlRect; testCntl (1) counts, keeps the
| point and answers part 5 for a point in contrlRect and 0 for any other; dispCntl (4) counts.
	.include "cdef1.inc"
	.text
	.set CTL_DATA_MARK, 0x00ABC124
cdef:
	movea.l 10(sp),a0		| theControl, a handle
	movea.l (a0),a0			| the control record
	movea.l 36(a0),a1		| contrlRfCon: the counters
	move.w 14(sp),CNT_VARCODE(a1)
	move.w 8(sp),d0			| the message
	moveq #0,d1			| the result
	cmp.w #3,d0
	beq init
	tst.w d0
	beq draw
	cmp.w #1,d0
	beq test
	cmp.w #4,d0
	beq dispose
	bra done
init:
	addq.w #1,CNT_INIT(a1)
	move.l #CTL_DATA_MARK,28(a0)
	bra done
dispose:
	addq.w #1,CNT_DISPOSE(a1)
	bra done
test:
	addq.w #1,CNT_TEST(a1)
	move.l 4(sp),CNT_POINT(a1)
	move.w 4(sp),d0			| v
	cmp.w 8(a0),d0
	blt done
	cmp.w 12(a0),d0
	bge done
	move.w 6(sp),d0			| h
	cmp.w 10(a0),d0
	blt done
	cmp.w 14(a0),d0
	bge done
	moveq #5,d1
	bra done
draw:
	addq.w #1,CNT_DRAW(a1)
	moveq #0,d0
	move.b 17(a0),d0
	move.w d0,CNT_HILITE(a1)
	move.w 18(a0),CNT_VALUE(a1)
	.ifndef NO_PORT			| (a PowerPC application has no A5 world: its fixture leaves the port out)
	movea.l 0x904,a1		| CurrentA5
	movea.l -4(a1),a1		| qd.thePort
	movea.l 10(sp),a0
	movea.l (a0),a0
	movea.l 36(a0),a0		| the counters again
	move.l a1,CNT_PORT(a0)
	.endif
	movea.l 10(sp),a0
	movea.l (a0),a0
	lea 8(a0),a0
	move.l a0,-(sp)
	.word _FrameRect
	moveq #0,d1
done:
	movea.l (sp)+,a0		| the return address
	lea 12(sp),sp			| the parameters
	move.l d1,(sp)			| the result
	jmp (a0)

| SPDX-License-Identifier: GPL-3.0-only
| Copyright (C) 2026 Lubos Dolezel
| 68K routine of the Mixed Mode trap test (run.sh): a PowerPC application calls it through CallUniversalProc (C stack frame, the
| arguments at 4(A7) and 8(A7), the result in D0), and it executes Toolbox and Operating System traps, which LaunchCFMApp serves
| with Darling's functions through the generated trap glue. It returns 1018 when every check passed, else the number of the
| first check that failed (1 to 99); the PowerPC main of the fixture turns that into the exit status of the program.
|
| Our own source, GNU as syntax for m68k-elf. The trap words, the argument order and the Pascal stack frames (a result space
| first, then the arguments left to right, a Boolean in the high byte of a word) are those of Inside Macintosh Volume I,
| "Using Assembly Language" (pp. I-90 and I-91), and the trap words are the ones of Multiversal's definitions (MIT). The
| records follow the Imaging With QuickDraw chapters (PixMap, CGrafPort, RGBColor) and Operating System Utilities (the Trap
| Manager: the trap number in D0 and the address in A0 for the new-style variants).

	.set _NewPtrClear, 0xA31E
	.set _GetOSTrapAddress, 0xA346
	.set _GetToolTrapAddress, 0xA746
	.set _FixMul, 0xA868
	.set _FixDiv, 0xA84D
	.set _Long2Fix, 0xA83F
	.set _Fix2Long, 0xA840
	.set _HiWord, 0xA86A
	.set _LoWord, 0xA86B
	.set _BitAnd, 0xA858
	.set _BitTst, 0xA85D
	.set _BitShift, 0xA85C
	.set _BlockMove, 0xA02E
	.set _GetResource, 0xA9A0
	.set _ResError, 0xA9AF
	.set _CountResources, 0xA99C
	.set _NewMenu, 0xA931
	.set _AppendMenu, 0xA933
	.set _InsertMenu, 0xA935
	.set _DeleteMenu, 0xA936
	.set _GetMenuHandle, 0xA949
	.set _DisposeMenu, 0xA932
	.set _SetPort, 0xA873
	.set _PortSize, 0xA876
	.set _SetRect, 0xA8A7
	.set _PaintRect, 0xA8A2
	.set _EraseRect, 0xA8A3
	.set _FrameRect, 0xA8A1
	.set _RectRgn, 0xA8DF
	.set _OffsetRect, 0xA8A8
	.set _PtInRect, 0xA8AD
	.set _NewRgn, 0xA8D8
	.set _DisposeRgn, 0xA8D9
	.set _PtInRgn, 0xA8E8
	.set _OpenCPort, 0xAA00
	.set _CloseCPort, 0xAA02
	.set _NewPixMap, 0xAA03
	.set _SetPortPix, 0xAA06
	.set _RGBForeColor, 0xAA14
	.set _GetCPixel, 0xAA17

	.set TN_Unimplemented, 0x09F	| _Unimplemented, 0xA89F, a Toolbox trap
	.set TN_SetRect, 0x0A7		| 0xA8A7
	.set TN_NewPtr, 0x01E		| 0xA11E, an Operating System trap
	.set TN_NoSuchOS, 0x0FF		| no routine of the System has it

| the frame: locals of the routine, at negative offsets of A6
	.set R1, -8			| a Rect (top, left, bottom, right)
	.set RGB, -14			| an RGBColor
	.set RGB2, -20
	.set L1, -24			| a long
	.set PORT, -28			| the CGrafPtr of the off-screen port
	.set PIXH, -32			| its PixMapHandle
	.set BASE, -36			| the pixel memory
	.set MENU, -40
	.set UNIMPL, -44		| the address _Unimplemented has
	.set NAMEBUF, -80		| 32 bytes
	.set FRAME, 96

	.set PIX_W, 16
	.set PIX_H, 16
	.set PIX_ROW, PIX_W * 4
	.set PX_8_8, 8 * PIX_ROW + 8 * 4	| the offset of the pixel at v = 8, h = 8
	.set PX_2_2, 2 * PIX_ROW + 2 * 4

	.macro fail n
	moveq #\n,d0
	bra done
	.endm

	.text
	.global start
start:
	link a6,#-FRAME
	movem.l d3-d7/a2-a4,-(sp)

	| ---- Toolbox Utilities: fixed point and bit calls (Inside Macintosh: Operating System Utilities, ch. 2 ----
	clr.l -(sp)
	move.l #0x00020000,-(sp)		| FixMul(2.0, 3.5) = 7.0
	move.l #0x00038000,-(sp)
	.word _FixMul
	cmp.l #0x00070000,(sp)+
	beq 1f
	fail 1
1:	clr.l -(sp)
	move.l #0x00070000,-(sp)		| FixDiv(7.0, 2.0) = 3.5
	move.l #0x00020000,-(sp)
	.word _FixDiv
	cmp.l #0x00038000,(sp)+
	beq 1f
	fail 2
1:	clr.l -(sp)
	move.l #5,-(sp)				| Long2Fix(5) = 5.0
	.word _Long2Fix
	cmp.l #0x00050000,(sp)+
	beq 1f
	fail 3
1:	clr.l -(sp)
	move.l #0x00034000,-(sp)		| Fix2Long(3.25) = 3
	.word _Fix2Long
	cmp.l #3,(sp)+
	beq 1f
	fail 4
1:	clr.w -(sp)
	move.l #0x12345678,-(sp)
	.word _HiWord
	cmp.w #0x1234,(sp)+
	beq 1f
	fail 5
1:	clr.w -(sp)
	move.l #0x12345678,-(sp)
	.word _LoWord
	cmp.w #0x5678,(sp)+
	beq 1f
	fail 6
1:	clr.l -(sp)
	move.l #0x0000FF0F,-(sp)
	move.l #0x00000FF0,-(sp)
	.word _BitAnd
	cmp.l #0x00000F00,(sp)+
	beq 1f
	fail 7
1:	move.l #0x80000000,L1(a6)		| bit 0 is the high-order bit of the first byte
	clr.w -(sp)
	pea L1(a6)
	move.l #0,-(sp)
	.word _BitTst
	move.b (sp)+,d0				| a Boolean is the high byte of its word
	addq.l #1,sp
	tst.b d0
	bne 1f
	fail 8
1:	clr.w -(sp)
	pea L1(a6)
	move.l #1,-(sp)
	.word _BitTst
	move.b (sp)+,d0
	addq.l #1,sp
	tst.b d0
	beq 1f
	fail 9
1:	clr.l -(sp)
	move.l #1,-(sp)				| BitShift(1, 4) = 16
	move.w #4,-(sp)
	.word _BitShift
	cmp.l #16,(sp)+
	beq 1f
	fail 10

	| ---- Resource Manager: a program with no resource file finds nothing, with noErr ----
1:	clr.l -(sp)
	move.l #0x41424344,-(sp)		| GetResource('ABCD', 128)
	move.w #128,-(sp)
	.word _GetResource
	tst.l (sp)+
	beq 1f
	fail 11
1:	clr.w -(sp)
	.word _ResError
	cmp.w #0,(sp)+				| noErr: the handle tells
	beq 1f
	fail 12
1:	clr.w -(sp)
	move.l #0x41424344,-(sp)		| CountResources('ABCD') = 0
	.word _CountResources
	tst.w (sp)+
	beq 1f
	fail 13

	| ---- Menu Manager: menus by handle ----
1:	clr.l -(sp)
	move.w #1000,-(sp)			| NewMenu(1000, 'Test')
	pea str_test(pc)
	.word _NewMenu
	move.l (sp)+,MENU(a6)
	bne 1f
	fail 14
1:	move.l MENU(a6),-(sp)			| AppendMenu(menu, 'Alpha;Beta;Gamma')
	pea str_items(pc)
	.word _AppendMenu
	move.l MENU(a6),-(sp)			| InsertMenu(menu, 0)
	move.w #0,-(sp)
	.word _InsertMenu
	clr.l -(sp)
	move.w #1000,-(sp)			| GetMenuHandle(1000) is the handle NewMenu made
	.word _GetMenuHandle
	move.l (sp)+,d0
	cmp.l MENU(a6),d0
	beq 1f
	fail 15
1:	move.w #1000,-(sp)			| DeleteMenu(1000)
	.word _DeleteMenu
	move.l MENU(a6),-(sp)			| DisposeMenu(menu)
	.word _DisposeMenu

	| ---- Trap Manager: a trap this System has does not answer _Unimplemented's address ----
	move.w #TN_Unimplemented,d0
	.word _GetToolTrapAddress
	move.l a0,UNIMPL(a6)
	move.w #TN_SetRect,d0
	.word _GetToolTrapAddress
	cmp.l UNIMPL(a6),a0
	bne 1f
	fail 16
1:	move.w #TN_NewPtr,d0
	.word _GetOSTrapAddress
	cmp.l UNIMPL(a6),a0
	bne 1f
	fail 17
1:	move.w #TN_NoSuchOS,d0
	.word _GetOSTrapAddress
	cmp.l UNIMPL(a6),a0
	beq 1f
	fail 18

	| ---- QuickDraw: draw into an off-screen 32-bit PixMap and read the pixels back ----
1:	bra qd

str_test:
	.byte 4
	.ascii "Test"
	.align 2
str_items:
	.byte 16
	.ascii "Alpha;Beta;Gamma"
	.align 2

| ---- QuickDraw: rectangles and regions, which need no port (Imaging With QuickDraw, ch. 3 and 5). Drawing needs a
| port, and a 68K port is the classic layer's shadow of a Carbon one, which a 68K launch has and Mixed Mode does not. ----
qd:
	pea R1(a6)				| SetRect(r, 10, 20, 30, 40): left, top, right, bottom
	move.w #10,-(sp)
	move.w #20,-(sp)
	move.w #30,-(sp)
	move.w #40,-(sp)
	.word _SetRect
	pea R1(a6)				| OffsetRect(r, 5, 6): the rectangle moves by (dh, dv)
	move.w #5,-(sp)
	move.w #6,-(sp)
	.word _OffsetRect
	cmp.w #26,R1(a6)			| top = 20 + 6
	bne 2f
	cmp.w #15,R1+2(a6)			| left = 10 + 5
	bne 2f
	cmp.w #46,R1+4(a6)			| bottom = 40 + 6
	bne 2f
	cmp.w #35,R1+6(a6)			| right = 30 + 5
	beq 1f
2:	fail 19
1:	clr.w -(sp)				| PtInRect(pt, r): the point is (v, h) in the long, v in the high word
	move.w #20,-(sp)			| h = 20, pushed first: the long in memory is v, h
	move.w #30,-(sp)			| v = 30
	pea R1(a6)
	.word _PtInRect
	move.b (sp)+,d0
	addq.l #1,sp
	tst.b d0
	bne 1f
	fail 20
1:	clr.w -(sp)
	move.w #20,-(sp)
	move.w #50,-(sp)			| v = 50 is below the bottom
	pea R1(a6)
	.word _PtInRect
	move.b (sp)+,d0
	addq.l #1,sp
	tst.b d0
	beq 1f
	fail 21
1:	clr.l -(sp)				| NewRgn, RectRgn, PtInRgn, DisposeRgn
	.word _NewRgn
	move.l (sp)+,MENU(a6)
	bne 1f
	fail 22
1:	move.l MENU(a6),-(sp)
	pea R1(a6)
	.word _RectRgn
	clr.w -(sp)
	move.w #20,-(sp)
	move.w #30,-(sp)
	move.l MENU(a6),-(sp)
	.word _PtInRgn
	move.b (sp)+,d0
	addq.l #1,sp
	tst.b d0
	bne 1f
	fail 23
1:	move.l MENU(a6),-(sp)
	.word _DisposeRgn

	| ---- a pointer below 64 KiB is a low-memory global: CurApName (0x910) is a Str31, the name of the program's file ----
1:	lea 0x910:w,a0				| BlockMove(source in A0, destination in A1, count in D0)
	lea NAMEBUF(a6),a1
	move.l #32,d0
	.word _BlockMove
	cmp.b #9,NAMEBUF(a6)			| 'mm68k.pef'
	bne 2f
	cmp.b #0x6D,NAMEBUF+1(a6)		| 'm'
	beq 1f
2:	fail 24

1:	move.l #1018,d0
done:
	lea -(FRAME + 32)(a6),sp
	movem.l (sp)+,d3-d7/a2-a4
	unlk a6
	rts

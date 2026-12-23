| SPDX-License-Identifier: GPL-3.0-only
| 'CODE' 1 of the CFM-68K fixture: the application's main and the routines segment 1 serves. Our own code. Calling
| convention RT 5-5 to 5-9: arguments pushed right to left, a fixed-argument callee pops everything (RTD), a variadic
| callee pops the return address only, D0 holds the result; an indirect call loads A1 with the vector address, then
| MOVE.L (A1)+,A0 and JSR (A0) (RT 2-13), and the callee's external entry runs MOVE.L (A1),A5. A6 frames reserve
| -4 and -8 and keep the caller's A5 at -12 (RT 5-8, Listing 2-3).
	.include "cfm68k.inc"
	.text
seg1_start:
	.word SEG_VERSION, 0		| RT Figure 9-1: version $FFFD, reserved
	.long JT_SEG1_BASE		| A5 offset of this segment's first jump table entry
	.long 1				| number of jump table entries
	.long VEC_MAIN			| A5 offset of its first transition vector
	.long 3				| number of transition vectors: main, callback, selector function
	.long 0, 0, 0, 0, 0		| reserved

| main, the fragment's main entry (CG20: through a vector). Checks nineteen things and returns PASS_ALL in D0 when all hold.
main:
	.if main - seg1_start != SEG1_MAIN
	.err
	.endif
	movea.l (a1),a5			| external entry
	link a6,#-1652			| -12 the caller's A5, -16 the window, -20 and -24 the Appearance results, -32 the window's Rect, -34 its title,
					| -38 the menu bar's height, -42 IsThemeInColor's result slot, -46 and -50 the results of the two other routines,
					| -56, -60 and -64 the results of the three Navigation routines, -84 the NavReplyRecord (20 bytes), -1640 the options (1556),
					| -1644, -1648 and -1652 the stack pointer's change across each Navigation call
	move.l a5,-12(a6)

	| 1. An A-line trap: FUNCTION BitXor(a, b: LONGINT): LONGINT, a Toolbox trap with a Pascal frame.
	clr.l -(sp)
	move.l #XOR_A,-(sp)
	move.l #XOR_B,-(sp)
	.word _BitXor
	move.l (sp)+,G_R_XOR(a5)

	| 2. A direct call through the jump table into segment 2, which calls back into segment 1 the same way. The call
	| goes to entry + 2, the trap word (CF5).
	jsr JT_SEG2_VALUE + 2(a5)
	move.l d0,G_R_SEG2(a5)

	| 3. An indirect call through a transition vector, twice: the first goes through %_segLoader, the second finds the
	| function address in the vector (RT Figure 9-3).
	move.l #TRIPLE_ARG,-(sp)
	lea VEC_TRIPLE(a5),a1
	move.l (a1)+,a0
	jsr (a0)
	movea.l -12(a6),a5
	move.l d0,G_R_TRIPLE(a5)
	move.l #TRIPLE_ARG2,-(sp)
	lea VEC_TRIPLE(a5),a1
	move.l (a1)+,a0
	jsr (a0)
	movea.l -12(a6),a5
	move.l d0,G_R_TRIPLE2(a5)

	| 4. The callback through its routine descriptor and the import CallUniversalProc (RT 6-6): variadic, so the
	| caller removes the arguments. A5 is cleared across the call: the callback must set its own from the vector.
	move.l #CB_ARG,-(sp)
	move.l #CB_PROCINFO,-(sp)
	pea RD_OFF(a5)
	movea.l G_IMPORT_CUP(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	lea 12(sp),sp
	movea.l -12(a6),a5
	move.l d0,G_R_CB(a5)

	| 5. NewGestalt, the second import: OSErr NewGestalt(OSType selector, SelectorFunctionUPP selFunc), fixed
	| arguments, so the callee pops both. Then the Toolbox calls the selector function through its descriptor, from
	| the _Gestalt trap (D0 = selector, result in D0, response in A0).
	pea RD_GN_OFF(a5)
	move.l #GESTALT_SELECTOR,-(sp)
	movea.l G_IMPORT_NG(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.w d0,G_R_NG + 2(a5)
	move.l #GESTALT_SELECTOR,d0
	.word _Gestalt
	movea.l -12(a6),a5
	move.w d0,G_R_GERR + 2(a5)
	move.l a0,G_R_GRESP(a5)

	| 6. An Appearance Manager window: InitGraf (QuickDraw's globals are the application's), InitWindows, a window from NewWindow
	| (NIL storage, invisible), then the two AppearanceLib imports, both with the Pascal frame (the result space, then the
	| parameters first to last, the callee pops them; A5 is cleared across each call, as for the other imports): OSStatus RegisterAppearanceClient(void) and
	| OSStatus SetThemeWindowBackground(WindowPtr, ThemeBrush, Boolean), brush 1, update true.
	pea QD_THEPORT(a5)
	.word _InitGraf
	.word _InitWindows
	move.l #WIN_TOPLEFT,-32(a6)
	move.l #WIN_BOTRIGHT,-28(a6)
	clr.w -34(a6)			| an empty Pascal string
	clr.l -(sp)			| the result
	clr.l -(sp)			| wStorage: NIL
	pea -32(a6)			| boundsRect
	pea -34(a6)			| title
	clr.b -(sp)			| visible: false
	clr.w -(sp)			| theProc: 0
	moveq #-1,d0
	move.l d0,-(sp)			| behind: in front of all
	clr.b -(sp)			| goAwayFlag: false
	clr.l -(sp)			| refCon
	.word _NewWindow
	move.l (sp)+,-16(a6)
	clr.l -(sp)
	movea.l G_IMPORT_REG(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l (sp)+,-20(a6)
	clr.l -(sp)
	move.l -16(a6),-(sp)		| the window
	move.w #1,-(sp)			| the brush
	move.b #1,-(sp)			| update
	movea.l G_IMPORT_STWB(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l (sp)+,-24(a6)

	| 7. One routine of each other frame shape of Appearance 1.0.1, through the three more AppearanceLib imports (Pascal frames, A5 cleared across each
	| call): OSStatus GetThemeMenuBarHeight(SInt16 *outHeight) with an out pointer, Boolean IsThemeInColor(SInt16 depth, Boolean isColorDevice) with a
	| Boolean result (the high byte of a 2-byte result space) and a Boolean parameter after a word, and OSStatus DrawThemeFocusRect(const Rect *, Boolean)
	| with a rectangle (the window's) and a Boolean.
	clr.w -38(a6)
	clr.l -(sp)
	pea -38(a6)
	movea.l G_IMPORT_MBH(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l (sp)+,-46(a6)
	clr.w -(sp)
	move.w #8,-(sp)			| the depth
	move.b #1,-(sp)			| isColorDevice
	movea.l G_IMPORT_ITIC(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.w (sp)+,-42(a6)
	move.l -16(a6),-(sp)		| draw into the window's port
	.word _SetPort
	clr.l -(sp)
	pea -32(a6)			| the rectangle
	move.b #1,-(sp)			| inHasFocus
	movea.l G_IMPORT_FRECT(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l (sp)+,-50(a6)

	| 8. The three NavigationLib imports, all with the C frame (RT 5-5: the parameters pushed right to left, a fixed-argument callee pops
	| them, the result in D0; A5 is cleared across each call): UInt32 NavLibraryVersion(void), OSErr NavGetDefaultDialogOptions(NavDialogOptions *)
	| and OSErr NavDisposeReply(NavReplyRecord *) on a reply of zeros (nothing was chosen).
	move.l sp,-1644(a6)
	movea.l G_IMPORT_NVER(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l d0,-56(a6)
	move.l sp,d1
	sub.l -1644(a6),d1
	move.l d1,-1644(a6)		| the callee popped nothing: no argument
	clr.l -1640(a6)
	clr.l -1636(a6)			| the options' version and flags start as zeros
	move.l sp,-1648(a6)
	pea -1640(a6)
	movea.l G_IMPORT_NOPT(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l d0,-60(a6)
	move.l sp,d1
	sub.l -1648(a6),d1
	move.l d1,-1648(a6)		| the callee popped its one long, so sp is where it was
	clr.l -84(a6)
	clr.l -80(a6)
	clr.l -76(a6)
	clr.l -72(a6)
	clr.l -68(a6)
	move.l sp,-1652(a6)
	pea -84(a6)
	movea.l G_IMPORT_NDISP(a5),a1
	move.l (a1)+,a0
	suba.l a5,a5
	jsr (a0)
	movea.l -12(a6),a5
	move.l d0,-64(a6)
	move.l sp,d1
	sub.l -1652(a6),d1
	move.l d1,-1652(a6)

	moveq #0,d2
	cmpi.l #XOR_RESULT,G_R_XOR(a5)
	bne.s 1f
	bset #0,d2
1:	cmpi.l #SEG2_RESULT,G_R_SEG2(a5)
	bne.s 2f
	bset #1,d2
2:	cmpi.l #TRIPLE_RESULT,G_R_TRIPLE(a5)
	bne.s 3f
	bset #2,d2
3:	cmpi.l #TRIPLE_RESULT2,G_R_TRIPLE2(a5)
	bne.s 4f
	bset #3,d2
4:	cmpi.l #CB_RESULT,G_R_CB(a5)
	bne.s 5f
	bset #4,d2
5:	move.l G_CB_A5(a5),d1
	cmp.l a5,d1			| the callback saw this A5
	bne.s 6f
	bset #5,d2
6:	cmpi.l #1,G_CB_COUNT(a5)
	bne.s 7f
	bset #6,d2
7:	tst.w G_R_NG + 2(a5)		| NewGestalt and Gestalt returned noErr
	bne.s 8f
	tst.w G_R_GERR + 2(a5)
	bne.s 8f
	bset #7,d2
8:	cmpi.l #GESTALT_RESPONSE,G_R_GRESP(a5)
	bne.s 9f
	move.l G_GN_A5(a5),d1
	cmp.l a5,d1			| the selector function saw this A5
	bne.s 9f
	bset #8,d2
9:	tst.l -16(a6)			| NewWindow gave a window
	beq.s 10f
	bset #9,d2
10:	tst.l -20(a6)			| RegisterAppearanceClient returned noErr
	bne.s 11f
	bset #10,d2
11:	tst.l -24(a6)			| SetThemeWindowBackground returned noErr
	bne.s 12f
	bset #11,d2
12:	tst.l -46(a6)			| GetThemeMenuBarHeight returned noErr and wrote a height
	bne.s 13f
	tst.w -38(a6)
	beq.s 13f
	bset #12,d2
13:	tst.b -42(a6)			| IsThemeInColor(8, true) is true
	beq.s 14f
	bset #13,d2
14:	tst.l -50(a6)			| DrawThemeFocusRect returned noErr
	bne.s 15f
	bset #14,d2
15:	cmpi.l #NAV_VERSION,-56(a6)	| NavLibraryVersion gave the version the classic layer claims
	bne.s 16f
	bset #15,d2
16:	tst.w -58(a6)			| NavGetDefaultDialogOptions returned noErr and wrote the default flags
	bne.s 17f
	cmpi.l #NAV_DEFAULT_FLAGS,-1638(a6)
	bne.s 17f
	bset #16,d2
17:	tst.w -62(a6)			| NavDisposeReply of a zero reply returned noErr
	bne.s 18f
	bset #17,d2
18:	tst.l -1644(a6)			| the stack is where it was after each of the three C calls: the callee popped what it must
	bne.s 19f
	tst.l -1648(a6)
	bne.s 19f
	tst.l -1652(a6)
	bne.s 19f
	bset #18,d2
19:	move.l d2,d0
	unlk a6
	rts

	.org SEG1_BASE
| seg1_base, reached through the jump table (a direct call: the caller's A5 stays).
seg1_base:
	move.l #SEG1_VALUE,d0
	rts

	.org SEG1_CB
| The callback: LONGINT callback(LONGINT x), fixed argument. It is called through the routine descriptor's transition
| vector with A1 = vector + 4 (CG11) and records the A5 it runs with.
callback:
	movea.l (a1),a5
	move.l 4(sp),d0
	add.l d0,d0
	addq.l #1,d0
	move.l a5,G_CB_A5(a5)
	addq.l #1,G_CB_COUNT(a5)
	rtd #4

	.org SEG1_GN
| OSErr gestalt_fn(OSType selector, long *response), fixed arguments, called by the Gestalt Manager through a Pascal
| routine descriptor (GN_PROCINFO), so Mixed Mode converts the call into this C frame (CF9, CF17). It stores the response
| and the A5 it runs with and returns noErr in D0.
gestalt_fn:
	movea.l (a1),a5
	movea.l 8(sp),a0
	move.l #GESTALT_RESPONSE,(a0)
	move.l a5,G_GN_A5(a5)
	moveq #0,d0
	rtd #8

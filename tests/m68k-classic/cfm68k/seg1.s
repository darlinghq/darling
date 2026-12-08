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

| main, the fragment's main entry (CG20: through a vector). Checks six things and returns PASS_ALL in D0 when all hold.
main:
	.if main - seg1_start != SEG1_MAIN
	.err
	.endif
	movea.l (a1),a5			| external entry
	link a6,#-16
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
9:	move.l d2,d0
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

| SPDX-License-Identifier: GPL-3.0-only
|
| The A-line trap dispatcher of the classic 68k layer, in 68k code, for the stub page's dispatcher region (vector 10, at
| 0x28, points into it). The bytes are embedded in classic_dispatch_code.h; tools/classic-dispatch/regen.py assembles
| this file and regenerates that header, and the classic_dispatch_array test fails if the two differ.
|
| Source: Inside Macintosh: Operating System Utilities, chapter 8 "Trap Manager" (Figures 8-6 to 8-10, "The Auto-Pop
| Bit", "Flag Bits"). Cross-check, behaviour only, nothing copied: Executor (MIT) src/base/dispatcher.cpp lines 257-302,
| for the OS trap's D1 and for the condition codes after it.
|
| The trap word, from the A-line instruction at the stacked pc (IM-TM Figures 8-7 and 8-9):
|   bit 11 clear: Operating System trap, table of 256 longs at 0x400 indexed by bits 7-0; bits 10 and 9 are flags for
|                 the routine, bit 8 set says the routine returns a value in A0 (the dispatcher does not restore A0)
|   bit 11 set:   Toolbox trap, table of 1024 longs at 0xE00 indexed by bits 9-0; bit 10 is auto-pop
|
| Exception frame (a 68000 pushes the first two fields, a 68010 and later add the format and vector word):
|   0(sp) status register word    2(sp) pc of the A-line instruction    6(sp) format/vector word (68010 and later)
| Both are first made into one layout, the 68010's with the pc moved up over the format word:
|   0(sp) status register word    2(sp) a word nobody reads    4(sp) pc of the A-line instruction
| which is also what an OS routine sees under its saved registers (IM-TM Figure 8-8: "unspecified long word", then the
| caller's pc). The dispatcher requires S = 1 in that stacked status register, so that the frame and the trap's arguments
| are on the same stack. Otherwise it ends at the report stub, the native stub of vector 10 (the end of the page's stub
| list; nothing else reaches it, since vector 10 points here).
|
| IM-TM says (p. 8-10) the dispatcher discards the status register. We restore it instead (plan section 3), so that a
| routine that raises the interrupt mask, and the trace bit, do not leak into the caller.
|
| Register use:
|   A Toolbox trap keeps every register, because a few Toolbox traps take register arguments (_ComponentDispatch and
|   _QDExtensions have their selector in D0).
|   An OS trap passes D0, A0 and A1 as the caller had them and D1 = the trap word, so the routine can read its flag bits
|   (IM promises the low word). D2 = 4 * the trap number and A2 = the routine's address, as in Executor; IM does not
|   promise the caller's D2 and A2 to a routine (it may change D0-D2 and A0-A2). The dispatcher restores D1, D2, A1, A2
|   and, if bit 8 is clear, A0 afterwards (IM-TM: "restores the value of registers D1, D2, A1, A2, and, if bit 8 is 0,
|   A0"); D0 and, if bit 8 is set, A0 come back from the routine, and TST.W D0 sets the condition codes (IM-TM: "just
|   before the trap dispatcher finishes execution, it tests the low-order word of register D0 with a TST.W"). Whether A0
|   is restored is decided from a copy of the trap word kept in the unspecified word, not from the return address, which
|   a patch may have changed.
|
| Entry points: dispatch_68010 for the 68010 and later, dispatch_68000 for the 68000. Vector 10 gets the one that fits the
| CPU model the image is built for.

	.text

	.globl	dispatch_68010
dispatch_68010:
	move.l	2(sp),4(sp)		| the pc moves up over the format word: sr, (old pc high word), pc
	bra.s	frame_ready

	.globl	dispatch_68000
dispatch_68000:
	move.w	(sp),-(sp)		| a copy of the sr below the frame: sr, (sr), pc

frame_ready:
	btst	#5,(sp)			| the S bit (0x2000) of the stacked sr, which is the high byte at (sp)
	bne.s	supervisor
	jmp	report(pc)		| user mode: the arguments are on the other stack; end with a report

supervisor:
	move.l	a0,-(sp)		| a0 is the one scratch register both paths need; sp: a0 (0), sr (4), word (6), pc (8)
	movea.l	8(sp),a0		| a0 = the A-line instruction's address
	btst	#3,(a0)			| bit 11 of the trap word, the high byte's bit 3
	bne.s	toolbox

| ---- Operating System trap ----------------------------------------------------------------------------------------------
os:
	movem.l	d1-d2/a1-a2,-(sp)	| sp: d1 d2 a1 a2 (0..15), a0 (16), sr (20), word (22), pc (24)
	move.w	(a0)+,d1		| d1 = the trap word, a0 = the address after it
	move.l	a0,24(sp)		| the return address of the trap
	move.w	d1,22(sp)		| and a copy of the trap word, for bit 8 after the routine
	movea.l	16(sp),a0		| a0 as the caller had it
	moveq	#0,d2
	move.b	d1,d2			| the trap number
	lsl.w	#2,d2			| d2 = 4 * the trap number
	movea.w	#0x400,a2		| the OS trap table
	movea.l	0(a2,d2.w),a2		| a2 = the routine
	jsr	(a2)			| the routine ends with RTS, below
	btst	#0,22(sp)		| bit 8 of the trap word: the routine returns a value in a0
	beq.s	os_restore
	move.l	a0,16(sp)		| so a0's slot gets the routine's value, not the caller's
os_restore:
	movem.l	(sp)+,d1-d2/a1-a2
	movea.l	(sp)+,a0
	move.w	(sp)+,sr		| the status register as it was, so T and the interrupt mask survive
	addq.w	#2,sp			| the unspecified word
	tst.w	d0			| the condition codes from D0.W, X unchanged
	rts				| to the instruction after the trap word

| ---- Toolbox trap -------------------------------------------------------------------------------------------------------
| The routine is entered by RTS from a stack that holds, from sp up: the status register to restore, the routine's address,
| the return address, the arguments. Everything before it is undone with no register changed.
toolbox:
	move.l	d0,-(sp)		| sp: d0 (0), a0 (4), sr (8), word (10), pc (12)
	move.w	(a0)+,d0		| d0 = the trap word, a0 = the address after it
	move.l	a0,12(sp)		| the return address of the trap
	andi.w	#0x3ff,d0		| the trap number
	lsl.w	#2,d0
	movea.w	#0xE00,a0		| the Toolbox trap table
	movea.l	0(a0,d0.w),a0		| a0 = the routine
	move.l	a0,-(sp)		| sp: routine (0), d0 (4), a0 (8), sr (12), word (14), pc (16)
	movea.l	16(sp),a0
	btst	#2,-2(a0)		| bit 10 of the trap word: auto-pop
	bne.s	autopop
	move.l	4(sp),d0		| the caller's d0 and a0 back
	movea.l	8(sp),a0
	move.w	12(sp),10(sp)		| the status register to restore, in the a0 slot's low half
	move.l	(sp),12(sp)		| the routine's address below the return address
	lea	10(sp),sp
	move.w	(sp)+,sr
	rts				| to the routine, with the return address on top of the arguments

| Auto-pop (IM-TM "The Auto-Pop Bit"): the return address of the trap is dropped, so the routine returns to the address
| above it, where the glue routine that executed the trap was called from.
autopop:
	move.l	4(sp),d0
	movea.l	8(sp),a0
	move.w	12(sp),14(sp)		| the status register to restore, over the unused word
	move.l	(sp),16(sp)		| the routine's address replaces the dropped return address
	lea	14(sp),sp
	move.w	(sp)+,sr
	rts

| ---- The routine of the JShieldCursor vector (0x808) ---------------------------------------------------------------------
| QUIRK: the low-memory vector JShieldCursor is known by name and address only (Multiversal QuickDraw.yaml). A program that
| calls it pushes the rectangle to shield, in global coordinates, by value: its top-left point first and then its
| bottom-right point, and the routine removes both (evidence: the call site of a 68K program of the era, inspected for
| diagnosis; inference tier, maintainer-approved 2026-12-24; GUESS.tsv CV1). The routine passes that rectangle to
| _ShieldCursor with a zero offset, so the cursor level is the one the trap keeps. Registers are kept, as the dispatcher
| keeps them for a Toolbox trap. Test: tests/m68k-classic/crsrvec1.
| Stack on entry: 0(sp) return address, 4(sp) bottom-right point, 8(sp) top-left point.
	.globl	shield_cursor_vector
shield_cursor_vector:
	move.l	4(sp),-(sp)		| bottom-right: sp: botRight (0), ret (4), botRight (8), topLeft (12)
	move.l	12(sp),-(sp)		| top-left: a Rect at sp: topLeft (0), botRight (4), ret (8), ...
	pea	(sp)			| shieldRect: the copy
	clr.l	-(sp)			| offsetPt (0,0): the rectangle is global already
	.short	0xA855			| _ShieldCursor (it removes its 8 bytes of arguments)
	addq.l	#8,sp			| the copy of the rectangle
	move.l	(sp),8(sp)		| the return address over the two points
	addq.l	#8,sp
	rts

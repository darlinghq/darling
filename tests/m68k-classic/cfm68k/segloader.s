| SPDX-License-Identifier: GPL-3.0-only
| The code section of the fixture's rseg 1 container: OUR MODEL of the app's own %_segLoader (RT 9-10) and its helpers.
| It is not Apple's routine and was written without reading any real one: RT says only that the routine "patches the
| _LoadSeg and _UnloadSeg A-line instructions so they can function properly in the CFM-68K runtime environment". Its
| contract (what it is entered with, when the patches go in, where a segment's offsets count from) is
| unspecified by RT: GUESS rows CG1, CG2, CG21 of src/libpef/CFM68K.md and CF1 to CF5 in README.md. Every test that
| uses this code says so.
|
| Position independent (PC-relative and A5-relative), so the container's code section needs no relocation.
	.include "cfm68k.inc"
	.text
segloader_start:

| %_segLoader, MODEL. Every application vector's first long holds this routine's address until its segment is loaded
| (RT Figure 9-3). A caller reaches it as an indirect call does (RT 2-13): MOVE.L (A1)+,A0 and JSR (A0), so A1 is the
| vector + 4 and the vector's third long is at 4(A1). The model loads the segment, rewrites the vector's first long with
| the function address (Figure 9-3, third state) and jumps there with the caller's stack, A1 and A5 untouched, so the
| routine's own external entry runs MOVE.L (A1),A5 as usual (RT 2-13); the model needs the app's A5 only for itself.
segloader:
	.if segloader - segloader_start != SEGLOADER_OFF
	.err
	.endif
	move.l a5,-(sp)			| the caller's A5, handed on unchanged
	movea.l (a1),a5			| the model's own use of the vector's second word
	move.l a1,-(sp)
	move.l 4(a1),d0			| segment number in bits 30 to 21, word offset in bits 20 to 0 (CF4)
	move.l d0,d1
	and.l #VEC_OFFSET_MASK,d1
	add.l d1,d1			| byte offset in the segment
	move.l d1,-(sp)
	moveq #VEC_SEGNO_SHIFT,d1
	lsr.l d1,d0
	and.w #VEC_SEGNO_MASK,d0		| segment number
	bsr load_segment		| a0 = the segment
	add.l (sp)+,a0			| a0 = the function
	movea.l (sp)+,a1		| a1 = vector + 4 again
	move.l a0,-4(a1)		| the vector now holds the function address
	movea.l (sp)+,a5
	jmp (a0)

	.org LOADSEG_PATCH_OFF
| The patched _LoadSeg, MODEL (CF5). A jump table entry is the segment number, _LoadSeg, the routine's byte offset (RT
| Figure 9-2); the application calls entry + 2, so the trap's return address is entry + 4: the segment number is at
| -4 and the offset at 0 from it. The jump table keeps its unloaded form.
loadseg_patch:
	movea.l (sp)+,a0		| the end of the entry that trapped
	move.l (a0),-(sp)		| the routine's byte offset
	move.w -4(a0),d0		| its segment
	bsr load_segment
	add.l (sp)+,a0
	jmp (a0)			| the caller's return address is on the stack

	.org UNLOADSEG_PATCH_OFF
| The patched _UnloadSeg, MODEL: PROCEDURE UnloadSeg(routineAddr: Ptr) pops its argument and does nothing (CG4).
unloadseg_patch:
	movea.l (sp)+,a0
	addq.l #4,sp
	jmp (a0)

	.org LOAD_SEGMENT_OFF
| In: D0.W = segment number 1 to 7. Out: A0 = the segment (its $FFFD header first). Loads the CODE resource once,
| locks it, checks its version word and remembers its address in G_SEGTAB. Preserves D3 and A2. A failure leaves the
| application, as the real routine's load-error vector would (RT B-5, model).
load_segment:
	movem.l d3/a2,-(sp)
	moveq #0,d3
	move.w d0,d3
	beq.s fail
	cmp.w #7,d3
	bhi.s fail
	lea G_SEGTAB(a5),a1
	move.l (a1,d3.l*4),d0
	bne.s 9f			| already loaded
	clr.l -(sp)			| FUNCTION GetResource(theType: ResType; theID: INTEGER): Handle
	move.l #CODE_TYPE,-(sp)
	move.w d3,-(sp)
	.word _GetResource
	movea.l (sp)+,a2
	move.l a2,d0
	beq.s fail
	movea.l a2,a0
	.word _HLock			| register based: A0 = the handle
	movea.l (a2),a0
	move.l a0,d0
	beq.s fail
	cmp.w #SEG_VERSION,(a0)
	bne.s fail
	lea G_SEGTAB(a5),a1
	move.l a0,(a1,d3.l*4)
	bra.s 8f
9:	movea.l d0,a0
8:	movem.l (sp)+,d3/a2
	rts
fail:
	.word _ExitToShell

	.org INSTALL_OFF
| The fragment's init function (CG2: installing the patches here is our choice, RT gives no timing). Called through the
| init vector, so A1 = the vector + 4, with a pointer to the fragment initialization block as its one argument and a
| result that must be 0 or preparation fails (RT 1-35, CF2); a fixed-argument callee pops its argument (RT 5-5). Remembers
| the original traps and installs the patches with _SetTrapAddress. The block is not read.
install:
	movea.l (a1),a5
	move.w #TN_LoadSeg,d0
	.word _GetToolTrapAddress	| A0 = the address of the trap
	move.l a0,G_ORIG_LOADSEG(a5)
	lea loadseg_patch(pc),a0
	move.w #TN_LoadSeg,d0
	.word _SetToolTrapAddress
	move.w #TN_UnloadSeg,d0
	.word _GetToolTrapAddress
	move.l a0,G_ORIG_UNLOADSEG(a5)
	lea unloadseg_patch(pc),a0
	move.w #TN_UnloadSeg,d0
	.word _SetToolTrapAddress
	moveq #0,d0			| noErr
	rtd #4

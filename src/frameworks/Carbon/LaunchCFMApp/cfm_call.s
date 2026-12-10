; SPDX-License-Identifier: GPL-3.0-only
; uint32_t cfm_call(const uint32_t *tvect, uint32_t arg): calls the CFM routine whose transition vector is at tvect with
; r3 = arg and returns its r3. It is the caller that a CFM compiler would have emitted, as Mac OS Runtime Architectures
; describes it (chapter 2, Transition Vectors; chapter 4, Calling Conventions): save r2 at 20(SP) before the call,
; load the entry point and the new r2 from the vector, call through the count register, restore r2 afterwards. The
; Mac OS X ABI Function Call Guide (32-bit PowerPC) gives the frame: the LR save word at 8(SP) of the calling frame, 24 bytes
; of linkage, room for 8 parameter words, 16-byte alignment. The text is plain for the Mach-O assembler and for the C
; preprocessor that darling_ppc.cmake puts in front of it (no quote marks in comments). tests/ppc-cfm/check_call.c checks
; its words against the toolchain assembler and tests/ppc-cfm/run_thunk.c runs it.
	.text
	.globl _cfm_call
_cfm_call:
	mflr r0
	stw r0, 8(r1)		; LR, in the frame of the function that called us
	stwu r1, -64(r1)	; 24 bytes of linkage, 32 of parameters, 8 spare: 64, a multiple of 16
	stw r2, 20(r1)		; the duty of a caller before a call through a vector
	mr r12, r3		; r12 holds the vector, as the glue of Listing 2-2 leaves it
	lwz r0, 0(r12)		; entry point
	lwz r2, 4(r12)		; the TOC of the callee
	mtctr r0
	mr r3, r4		; the argument: main and term ignore it, init reads its fragment initialization block there
	bctrl
	lwz r2, 20(r1)		; r2 is ours again, whatever the callee did to it
	addi r1, r1, 64
	lwz r0, 8(r1)
	mtlr r0
	blr			; r3 is what the callee returned

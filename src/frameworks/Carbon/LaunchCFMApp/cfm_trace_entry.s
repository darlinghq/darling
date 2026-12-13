; SPDX-License-Identifier: GPL-3.0-only
; The entry that the thunks of cfm_trace.c share (the thunk is li r11,index then a jump here). It stands between PEF code and a
; function of the process, for DARLING_PPC_TRACE=calls: it keeps the parameter registers r3 to r10 and f1 to f13 and the first
; eight words of the stack parameters, calls cfm_trace_enter(index, gprs, fprs, lr), which gives the function to call, calls it with
; the registers and stack parameters it was called with, keeps what it returned (r3, r4, f1), calls cfm_trace_leave(index, result,
; f1) and returns that. The frame is 256 bytes: 24 of linkage, 64 of parameter area, then the saved registers. The link register
; is kept in the frame too (at 248), not read back from the caller's linkage area: a called function may overwrite that area. AltiVec
; parameters are not kept. The text is plain, as cfm_call.s is (no quote marks in comments).
	.text
	.globl _cfm_trace_entry
_cfm_trace_entry:
	mflr r0
	stw r0, 8(r1)
	stwu r1, -256(r1)
	stw r0, 248(r1)
	stw r3, 88(r1)
	stw r4, 92(r1)
	stw r5, 96(r1)
	stw r6, 100(r1)
	stw r7, 104(r1)
	stw r8, 108(r1)
	stw r9, 112(r1)
	stw r10, 116(r1)
	stfd f1, 120(r1)
	stfd f2, 128(r1)
	stfd f3, 136(r1)
	stfd f4, 144(r1)
	stfd f5, 152(r1)
	stfd f6, 160(r1)
	stfd f7, 168(r1)
	stfd f8, 176(r1)
	stfd f9, 184(r1)
	stfd f10, 192(r1)
	stfd f11, 200(r1)
	stfd f12, 208(r1)
	stfd f13, 216(r1)
	stw r11, 224(r1)
	; the stack parameters after the eighth word: the caller keeps them at 56(r1) of its own frame, which is 312(r1) now
	lwz r0, 312(r1)
	stw r0, 56(r1)
	lwz r0, 316(r1)
	stw r0, 60(r1)
	lwz r0, 320(r1)
	stw r0, 64(r1)
	lwz r0, 324(r1)
	stw r0, 68(r1)
	lwz r0, 328(r1)
	stw r0, 72(r1)
	lwz r0, 332(r1)
	stw r0, 76(r1)
	lwz r0, 336(r1)
	stw r0, 80(r1)
	lwz r0, 340(r1)
	stw r0, 84(r1)
	mr r3, r11
	addi r4, r1, 88
	addi r5, r1, 120
	lwz r6, 248(r1)
	bl _cfm_trace_enter
	mtctr r3
	lwz r3, 88(r1)
	lwz r4, 92(r1)
	lwz r5, 96(r1)
	lwz r6, 100(r1)
	lwz r7, 104(r1)
	lwz r8, 108(r1)
	lwz r9, 112(r1)
	lwz r10, 116(r1)
	lfd f1, 120(r1)
	lfd f2, 128(r1)
	lfd f3, 136(r1)
	lfd f4, 144(r1)
	lfd f5, 152(r1)
	lfd f6, 160(r1)
	lfd f7, 168(r1)
	lfd f8, 176(r1)
	lfd f9, 184(r1)
	lfd f10, 192(r1)
	lfd f11, 200(r1)
	lfd f12, 208(r1)
	lfd f13, 216(r1)
	bctrl
	stw r3, 228(r1)
	stw r4, 232(r1)
	stfd f1, 240(r1)
	lwz r3, 224(r1)
	addi r4, r1, 228
	addi r5, r1, 240
	bl _cfm_trace_leave
	lwz r3, 228(r1)
	lwz r4, 232(r1)
	lfd f1, 240(r1)
	lwz r0, 248(r1)
	addi r1, r1, 256
	mtlr r0
	blr

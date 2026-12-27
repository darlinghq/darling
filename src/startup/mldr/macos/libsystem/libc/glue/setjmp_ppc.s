; SPDX-License-Identifier: GPL-3.0-only
; setjmp/longjmp for 32-bit big-endian Darwin ppc. jmp_buf (256 bytes) holds r1, cr, lr, r13..r31, f14..f31 (232 bytes).
; The signal mask is not saved: nothing here installs handlers (the _ and sig variants are the same code).
	.text
	.macro SETJMP
	.globl $0
	.align 2
$0:
	stw r1, 0(r3)
	mfcr r0
	stw r0, 4(r3)
	mflr r0
	stw r0, 8(r3)
	stw r13, 12(r3)
	stw r14, 16(r3)
	stw r15, 20(r3)
	stw r16, 24(r3)
	stw r17, 28(r3)
	stw r18, 32(r3)
	stw r19, 36(r3)
	stw r20, 40(r3)
	stw r21, 44(r3)
	stw r22, 48(r3)
	stw r23, 52(r3)
	stw r24, 56(r3)
	stw r25, 60(r3)
	stw r26, 64(r3)
	stw r27, 68(r3)
	stw r28, 72(r3)
	stw r29, 76(r3)
	stw r30, 80(r3)
	stw r31, 84(r3)
	stfd f14, 88(r3)
	stfd f15, 96(r3)
	stfd f16, 104(r3)
	stfd f17, 112(r3)
	stfd f18, 120(r3)
	stfd f19, 128(r3)
	stfd f20, 136(r3)
	stfd f21, 144(r3)
	stfd f22, 152(r3)
	stfd f23, 160(r3)
	stfd f24, 168(r3)
	stfd f25, 176(r3)
	stfd f26, 184(r3)
	stfd f27, 192(r3)
	stfd f28, 200(r3)
	stfd f29, 208(r3)
	stfd f30, 216(r3)
	stfd f31, 224(r3)
	li r3, 0
	blr
	.endmacro

	.macro LONGJMP
	.globl $0
	.align 2
$0:
	lwz r1, 0(r3)
	lwz r0, 4(r3)
	mtcrf 0xff, r0
	lwz r0, 8(r3)
	mtlr r0
	lwz r13, 12(r3)
	lwz r14, 16(r3)
	lwz r15, 20(r3)
	lwz r16, 24(r3)
	lwz r17, 28(r3)
	lwz r18, 32(r3)
	lwz r19, 36(r3)
	lwz r20, 40(r3)
	lwz r21, 44(r3)
	lwz r22, 48(r3)
	lwz r23, 52(r3)
	lwz r24, 56(r3)
	lwz r25, 60(r3)
	lwz r26, 64(r3)
	lwz r27, 68(r3)
	lwz r28, 72(r3)
	lwz r29, 76(r3)
	lwz r30, 80(r3)
	lwz r31, 84(r3)
	lfd f14, 88(r3)
	lfd f15, 96(r3)
	lfd f16, 104(r3)
	lfd f17, 112(r3)
	lfd f18, 120(r3)
	lfd f19, 128(r3)
	lfd f20, 136(r3)
	lfd f21, 144(r3)
	lfd f22, 152(r3)
	lfd f23, 160(r3)
	lfd f24, 168(r3)
	lfd f25, 176(r3)
	lfd f26, 184(r3)
	lfd f27, 192(r3)
	lfd f28, 200(r3)
	lfd f29, 208(r3)
	lfd f30, 216(r3)
	lfd f31, 224(r3)
	mr r3, r4
	cmpwi r3, 0
	bne 1f
	li r3, 1
1:	blr
	.endmacro

	SETJMP _setjmp
	SETJMP __setjmp
	SETJMP _sigsetjmp
	LONGJMP _longjmp
	LONGJMP __longjmp
	LONGJMP _siglongjmp

; GCC out-of-line GPR save/restore helpers (r11 = caller frame pointer; private so they never clash with crt_ppc.s).
	.private_extern saveGPR
	.globl saveGPR
	.align 2
saveGPR:
	stw r13, -76(r11)
	stw r14, -72(r11)
	stw r15, -68(r11)
	stw r16, -64(r11)
	stw r17, -60(r11)
	stw r18, -56(r11)
	stw r19, -52(r11)
	stw r20, -48(r11)
	stw r21, -44(r11)
	stw r22, -40(r11)
	stw r23, -36(r11)
	stw r24, -32(r11)
	stw r25, -28(r11)
	stw r26, -24(r11)
	stw r27, -20(r11)
	stw r28, -16(r11)
	stw r29, -12(r11)
	stw r30, -8(r11)
	stw r31, -4(r11)
	blr

	.private_extern restGPRx
	.globl restGPRx
	.align 2
restGPRx:
	lwz r13, -76(r11)
	lwz r14, -72(r11)
	lwz r15, -68(r11)
	lwz r16, -64(r11)
	lwz r17, -60(r11)
	lwz r18, -56(r11)
	lwz r19, -52(r11)
	lwz r20, -48(r11)
	lwz r21, -44(r11)
	lwz r22, -40(r11)
	lwz r23, -36(r11)
	lwz r24, -32(r11)
	lwz r25, -28(r11)
	lwz r26, -24(r11)
	lwz r27, -20(r11)
	lwz r28, -16(r11)
	lwz r29, -12(r11)
	lwz r30, -8(r11)
	lwz r31, -4(r11)
	lwz r0, 8(r11)
	mtlr r0
	blr

	.private_extern restGPR
	.globl restGPR
	.align 2
restGPR:
	lwz r13, -76(r11)
	lwz r14, -72(r11)
	lwz r15, -68(r11)
	lwz r16, -64(r11)
	lwz r17, -60(r11)
	lwz r18, -56(r11)
	lwz r19, -52(r11)
	lwz r20, -48(r11)
	lwz r21, -44(r11)
	lwz r22, -40(r11)
	lwz r23, -36(r11)
	lwz r24, -32(r11)
	lwz r25, -28(r11)
	lwz r26, -24(r11)
	lwz r27, -20(r11)
	lwz r28, -16(r11)
	lwz r29, -12(r11)
	lwz r30, -8(r11)
	lwz r31, -4(r11)
	blr

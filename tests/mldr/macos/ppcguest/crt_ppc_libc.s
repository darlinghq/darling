; SPDX-License-Identifier: GPL-3.0-only
; Entry stub for ppc guests linked against our musl-based libSystem.B.dylib:
; calls libc_init(argc, argv, envp, apple), then main(argc, argv, envp, apple), then exit(r3).
; Uses bound data pointers because ppc ld64 cannot emit stubs with compressed dyld info.
	.text
	.globl start
	.align 2
start:
	lwz r3, 0(r1)
	addi r4, r1, 4
	slwi r5, r3, 2
	add r5, r4, r5
	addi r5, r5, 4
	mr r6, r5
Lscan:
	lwz r7, 0(r6)
	addi r6, r6, 4
	cmpwi r7, 0
	bne Lscan
	mr r28, r3
	mr r29, r4
	mr r30, r5
	mr r31, r6
	li r0, 0
	stwu r0, -64(r1)
	bcl 20, 31, Lpic
Lpic:
	mflr r27
	addis r12, r27, ha16(Llibc_init-Lpic)
	lwz r12, lo16(Llibc_init-Lpic)(r12)
	mtctr r12
	bctrl
	mr r3, r28
	mr r4, r29
	mr r5, r30
	mr r6, r31
	bl _main
	addis r12, r27, ha16(Lexit-Lpic)
	lwz r12, lo16(Lexit-Lpic)(r12)
	mtctr r12
	bctrl
	trap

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

; Darwin ppc out-of-line FP save/restore helpers (r0 holds caller LR on entry to saveFP; entry+4*k saves/restores f(14+k)..f31).
	.globl saveFP
	.align 2
saveFP:
	stfd f14, -144(r1)
	stfd f15, -136(r1)
	stfd f16, -128(r1)
	stfd f17, -120(r1)
	stfd f18, -112(r1)
	stfd f19, -104(r1)
	stfd f20, -96(r1)
	stfd f21, -88(r1)
	stfd f22, -80(r1)
	stfd f23, -72(r1)
	stfd f24, -64(r1)
	stfd f25, -56(r1)
	stfd f26, -48(r1)
	stfd f27, -40(r1)
	stfd f28, -32(r1)
	stfd f29, -24(r1)
	stfd f30, -16(r1)
	stfd f31, -8(r1)
	stw r0, 8(r1)
	blr

	.globl restFP
	.align 2
restFP:
	lfd f14, -144(r1)
	lfd f15, -136(r1)
	lfd f16, -128(r1)
	lfd f17, -120(r1)
	lfd f18, -112(r1)
	lfd f19, -104(r1)
	lfd f20, -96(r1)
	lfd f21, -88(r1)
	lfd f22, -80(r1)
	lfd f23, -72(r1)
	lfd f24, -64(r1)
	lfd f25, -56(r1)
	lfd f26, -48(r1)
	lfd f27, -40(r1)
	lfd f28, -32(r1)
	lfd f29, -24(r1)
	lfd f30, -16(r1)
	lfd f31, -8(r1)
	lwz r0, 8(r1)
	mtlr r0
	blr

	.data
	.align 2
Llibc_init: .long _libc_init
Lexit:      .long _exit

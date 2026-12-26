; SPDX-License-Identifier: GPL-3.0-only
; Guest entry: the stack holds [argc][argv..., 0][envp..., 0][apple..., 0]; calls main(argc, argv, envp, apple), then exit(r3).
; saveGPR, restGPR, restGPRx: GCC's out-of-line register helpers (r11 = frame pointer; restGPRx also returns via the saved LR).
	.text
	.globl start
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
	li r0, 0
	stwu r0, -64(r1)
	bl _main
	li r0, 1
	sc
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

/* SPDX-License-Identifier: GPL-3.0-only */
/* PowerPC Darwin ABI non-volatile GPR save/restore helpers (private to libdarling-m68k.dylib). */
	.text
	.align 2
	.private_extern saveGPR
	.globl saveGPR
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

	.align 2
	.private_extern restGPR
	.globl restGPR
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

	.align 2
	.private_extern restGPRx
	.globl restGPRx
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
	mr r1, r11
	mtlr r0
	blr

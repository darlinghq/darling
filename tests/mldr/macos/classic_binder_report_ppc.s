; SPDX-License-Identifier: GPL-3.0-only
; Appended to the ppc classic test guests (library and program). A guest that finds a bound or slid value wrong calls _classic_report BEFORE it
; uses the value: r3 = a text in which each '@' is replaced by 8 hex digits (the first by r4, the second by r5), r4 = got, r5 = want. It writes
; the line and ends the guest with status 0, so that the run fails with a line of its own and the crash never comes. Raw syscalls only: it must not
; depend on a binding, a relocation or a stub, since those are what the defect may break. Addresses of the texts are taken from the pc.
	.text
	.align 2
_classic_report:
	stwu r1, -160(r1)
	addi r6, r1, 32
	addi r7, r1, 32
	subi r3, r3, 1
Lcr_next:
	lbzu r0, 1(r3)
	cmpwi r0, 0
	beq Lcr_done
	cmpwi r0, 64
	bne Lcr_copy
	li r8, 8
	mtctr r8
Lcr_hex:
	rlwinm r9, r4, 4, 28, 31
	rlwinm r4, r4, 4, 0, 31
	cmpwi r9, 10
	addi r9, r9, 48
	blt Lcr_dig
	addi r9, r9, 39
Lcr_dig:
	stb r9, 0(r6)
	addi r6, r6, 1
	bdnz Lcr_hex
	mr r4, r5
	b Lcr_next
Lcr_copy:
	stb r0, 0(r6)
	addi r6, r6, 1
	b Lcr_next
Lcr_done:
	subf r5, r7, r6
	mr r4, r7
	li r3, 1
	li r0, 4
	sc
	nop
	nop
	li r3, 0
	li r0, 1
	sc
	trap

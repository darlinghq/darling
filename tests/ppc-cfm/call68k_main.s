; SPDX-License-Identifier: GPL-3.0-only
; The main of the PowerPC caller of run_m68k_call.c, in the container of the hello fixture, where r2 is the data section (the
; TOC) when it runs. It is what a CFM compiler would emit for r3 = call68k(vector, a, b, c): the arguments come from TOC slots
; that the test fills (8 the transition vector of the routine that crosses to the 68k engine, 12 the vector of the 68k routine,
; 16 to 24 its three arguments), r2 is saved before the call through the vector and restored after it (Mac OS Runtime
; Architectures, chapter 2, Transition Vectors; chapter 4, Calling Conventions), and r3 comes back as main returns it.
; At most 24 words: that is the room hello's main has.
	.text
	.globl _main
_main:
	mflr r0
	stw r0, 8(r1)
	stwu r1, -64(r1)
	lwz r12, 8(r2)
	lwz r3, 12(r2)
	lwz r4, 16(r2)
	lwz r5, 20(r2)
	lwz r6, 24(r2)
	stw r2, 20(r1)
	lwz r0, 0(r12)
	lwz r2, 4(r12)
	mtctr r0
	bctrl
	lwz r2, 20(r1)
	addi r1, r1, 64
	lwz r0, 8(r1)
	mtlr r0
	blr

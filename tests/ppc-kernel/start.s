; Copyright (C) 2026 Lubos Dolezel
; The entry of the freestanding ppc kernel test (kernel.c): calls ppc_kernel_main(argc, argv, envp, applep)
; r1 -> Mach-O header address, argc, argv..., 0, envp..., 0, apple..., 0
	.text
	.globl start
start:
	lwz r3, 4(r1)		; argc
	addi r4, r1, 8		; argv
	slwi r5, r3, 2
	add r5, r4, r5
	addi r5, r5, 4		; envp
	mr r6, r5
1:	lwz r0, 0(r6)
	addi r6, r6, 4
	cmpwi r0, 0
	bne 1b			; r6: applep
	clrrwi r1, r1, 4
	li r0, 0
	stwu r0, -64(r1)
	bl _ppc_kernel_main
	b .

; long ppc_kernel_bsd(long nr, long a1, long a2, long a3): as the BSD stubs make the call
	.globl _ppc_kernel_bsd
_ppc_kernel_bsd:
	mr r0, r3
	mr r3, r4
	mr r4, r5
	mr r5, r6
	mflr r11
	bl __darling_bsd_syscall
	mtlr r11
	blr

; long ppc_kernel_mach(long negated_nr, long a1, long a2, long a3): as the Mach trap stubs
	.globl _ppc_kernel_mach
_ppc_kernel_mach:
	mr r0, r3
	mr r3, r4
	mr r4, r5
	mr r5, r6
	b __darling_mach_syscall

; long ppc_kernel_count(long n): n times eight additions (jit_protection in kernel.c copies it to another page, so it
; has no references to its own text)
	.globl _ppc_kernel_count_begin
	.globl _ppc_kernel_count
	.globl _ppc_kernel_count_end
_ppc_kernel_count_begin:
_ppc_kernel_count:
	mtctr r3
	li r3, 0
1:	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	addi r3, r3, 1
	bdnz 1b
	blr
_ppc_kernel_count_end:

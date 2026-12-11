# SPDX-License-Identifier: GPL-3.0-only
# Raw-syscall entry stub for a static i386 Mach-O: write(1, msg, 8); exit(main()). BSD syscalls via int 0x80,
# arguments on the stack under a dummy return slot.
	.text
	.globl	_start
_start:
	call	_main
	movl	%eax, %esi
	pushl	$8
	pushl	$msg
	pushl	$1
	pushl	$0
	movl	$4, %eax
	int	$0x80
	addl	$16, %esp
	pushl	%esi
	pushl	$0
	movl	$1, %eax
	int	$0x80
	.cstring
msg:	.asciz	"hi i386\n"

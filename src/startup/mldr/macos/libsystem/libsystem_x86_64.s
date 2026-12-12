// SPDX-License-Identifier: GPL-3.0-only
// Private x86_64 libSystem.B.dylib: raw BSD syscall stubs, no dependencies. rax = 0x2000000 | number,
// arguments rdi rsi rdx r10 r8 r9; on failure the kernel sets the carry flag and returns errno in rax.
.text
.macro STUB name, num
.globl _\name
.p2align 4
_\name:
	movq %rcx, %r10
	movl $(0x2000000 + \num), %eax
	syscall
	jc Lseterr
	ret
.endm

STUB write, 4
STUB read, 3
STUB open, 5
STUB close, 6
STUB getpid, 20
STUB exit, 1     // no atexit handlers or stdio exist here, so exit and _exit are the same call
STUB _exit, 1
STUB mmap, 197
STUB munmap, 73
STUB mprotect, 74
STUB lseek, 199

// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 4
_nanosleep:
	movq 8(%rdi), %rax
	movq (%rdi), %rcx
	movabsq $1000000000, %rdx
	cmpq %rdx, %rax
	jae Lnsec_bad
	xorl %edx, %edx
	movl $1000, %esi
	divq %rsi
	subq $16, %rsp
	movq %rcx, (%rsp)
	movq %rax, 8(%rsp)
	movq %rsp, %r8
	xorl %edi, %edi
	xorl %esi, %esi
	xorl %edx, %edx
	xorl %r10d, %r10d
	movl $(0x2000000 + 93), %eax
	syscall
	leaq 16(%rsp), %rsp  // lea does not touch the carry flag
	jc Lseterr
	xorl %eax, %eax
	ret
Lnsec_bad:
	movl $22, %eax
	jmp Lseterr

// ld64 wants dyld_stub_binder defined here; nothing calls it under -bind_at_load, so it fails loud.
.globl dyld_stub_binder
.p2align 4
dyld_stub_binder:
	// Nothing in this image resolves lazy binds (guests link -bind_at_load): say so on stderr and exit 71.
	movl $(0x2000000 + 4), %eax
	movl $2, %edi
	leaq Lnolazy(%rip), %rsi
	movl $(Lnolazy_end - Lnolazy), %edx
	syscall
	movl $(0x2000000 + 1), %eax
	movl $71, %edi
	syscall
	ud2
Lnolazy:
	.ascii "dyld_stub_binder: lazy binding is not supported\n"
Lnolazy_end:

// Error tail: errno = eax, return -1.
.p2align 4
Lseterr:
	leaq Lerrno(%rip), %rcx
	movl %eax, (%rcx)
	movq $-1, %rax
	ret

// int *__error(void): the address of errno
.globl ___error
.p2align 4
___error:
	leaq Lerrno(%rip), %rax
	ret

.data
.p2align 2
Lerrno:
	.long 0

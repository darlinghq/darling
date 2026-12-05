/*
This file is part of Darling.

Copyright (C) 2026 Lubos Dolezel

Darling is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Darling is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

// i386 guest functions for tests/mldr/emu_compat32.c. They run in compatibility mode at their link address, so the
// test is linked without PIE (below 4 GiB). All are cdecl and make Linux i386 syscalls with int $0x80.

#define NR_exit         1
#define NR_fork         2
#define NR_write        4
#define NR_waitpid      7
#define NR_execve       11
#define NR_getpid       20
#define NR_kill         37
#define NR_munmap       91
#define NR_rt_sigreturn 173
#define NR_rt_sigaction 174
#define NR_rt_sigprocmask 175
#define NR_mmap2        192
#define NR_set_thread_area 243

	.code32
	.text

// uint32_t g32_add(uint32_t a, uint32_t b)
	.globl g32_add
g32_add:
	movl	4(%esp), %eax
	addl	8(%esp), %eax
	ret

// int g32_write(int fd, const void* buf, uint32_t len)
	.globl g32_write
g32_write:
	pushl	%ebx
	movl	8(%esp), %ebx
	movl	12(%esp), %ecx
	movl	16(%esp), %edx
	movl	$NR_write, %eax
	int	$0x80
	popl	%ebx
	ret

// uint32_t g32_mmap(uint32_t len): anonymous read-write mapping, or -errno
	.globl g32_mmap
g32_mmap:
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	pushl	%ebp
	xorl	%ebx, %ebx
	movl	20(%esp), %ecx
	movl	$3, %edx		// PROT_READ | PROT_WRITE
	movl	$0x22, %esi		// MAP_PRIVATE | MAP_ANONYMOUS
	movl	$-1, %edi
	xorl	%ebp, %ebp
	movl	$NR_mmap2, %eax
	int	$0x80
	popl	%ebp
	popl	%edi
	popl	%esi
	popl	%ebx
	ret

// int g32_munmap(uint32_t addr, uint32_t len)
	.globl g32_munmap
g32_munmap:
	pushl	%ebx
	movl	8(%esp), %ebx
	movl	12(%esp), %ecx
	movl	$NR_munmap, %eax
	int	$0x80
	popl	%ebx
	ret

// Sets a TLS descriptor with base `base` (entry *entry, or a new one when it is -1, which is then stored there) and
// returns its selector, or -errno.
set_tls_entry:
	// in: %ecx = base, %edx = entry pointer; out: %eax
	pushl	%ebx
	subl	$16, %esp
	movl	(%edx), %eax
	movl	%eax, 0(%esp)		// entry_number
	movl	%ecx, 4(%esp)		// base_addr
	movl	$0xfffff, 8(%esp)	// limit
	movl	$0x51, 12(%esp)		// seg_32bit, limit_in_pages, useable
	movl	%esp, %ebx
	movl	$NR_set_thread_area, %eax
	int	$0x80
	testl	%eax, %eax
	jnz	1f
	movl	0(%esp), %eax
	movl	%eax, (%edx)
	shll	$3, %eax
	orl	$3, %eax
1:
	addl	$16, %esp
	popl	%ebx
	ret

// uint32_t g32_tsd_call(uint32_t tsd_base, int* entry, uint32_t (*stub)(uint32_t), uint32_t magic)
//
// What Darling's i386 libsystem_kernel does for the Darwin TSD: set_thread_area, then %fs. Stores magic at %fs:0,
// calls the stub (into 64-bit code, which needs its own FS base) with magic, and returns the stub's result plus
// what %fs:0 holds afterwards (the stub must have left %fs to the guest); -errno if set_thread_area fails.
	.globl g32_tsd_call
g32_tsd_call:
	pushl	%ebx
	movl	8(%esp), %ecx
	movl	12(%esp), %edx
	call	set_tls_entry
	cmpl	$-4096, %eax
	ja	9f
	movl	%eax, %fs
	movl	20(%esp), %eax
	movl	%eax, %fs:0
	subl	$12, %esp
	pushl	%eax
	call	*16+16(%esp)
	addl	$16, %esp
	addl	%fs:0, %eax
9:
	popl	%ebx
	ret

// uint32_t g32_gs_read(uint32_t base, int* entry): loads %gs with a descriptor of its own, reads %gs:0 and puts the
// previous %gs back (guest code that needs %gs must, as the backend keeps its thread block there)
	.globl g32_gs_read
g32_gs_read:
	pushl	%ebx
	pushl	%esi
	movl	12(%esp), %ecx
	movl	16(%esp), %edx
	call	set_tls_entry
	cmpl	$-4096, %eax
	ja	9f
	movw	%gs, %si
	movl	%eax, %gs
	movl	%gs:0, %eax
	movw	%si, %gs
9:
	popl	%esi
	popl	%ebx
	ret

// uint32_t g32_call1(uint32_t (*fn)(uint32_t), uint32_t arg)
	.globl g32_call1
g32_call1:
	subl	$12, %esp
	pushl	20(%esp)
	call	*20(%esp)
	addl	$16, %esp
	ret

// void g32_call_double(double (*fn)(void), double* out): the result comes back in ST(0)
	.globl g32_call_double
g32_call_double:
	subl	$12, %esp
	call	*16(%esp)
	movl	20(%esp), %ecx
	fstpl	(%ecx)
	addl	$12, %esp
	ret

// uint32_t g32_loop_calls(uint32_t (*fn)(uint32_t), uint32_t count, uint32_t magic): calls fn(i) count times and
// returns how many times %fs:0 did not hold magic afterwards
	.globl g32_loop_calls
g32_loop_calls:
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	xorl	%esi, %esi		// i
	xorl	%edi, %edi		// mismatches
1:
	cmpl	20(%esp), %esi
	jae	2f
	subl	$12, %esp
	pushl	%esi
	call	*32(%esp)
	addl	$16, %esp
	movl	%fs:0, %eax
	cmpl	24(%esp), %eax
	je	3f
	incl	%edi
3:
	incl	%esi
	jmp	1b
2:
	movl	%edi, %eax
	popl	%edi
	popl	%esi
	popl	%ebx
	ret

// int g32_fork_exit(uint32_t code): fork; the child writes nothing and exits with code, the parent returns the
// child's wait status
	.globl g32_fork_exit
g32_fork_exit:
	pushl	%ebx
	movl	$NR_fork, %eax
	int	$0x80
	testl	%eax, %eax
	jnz	1f
	movl	8(%esp), %ebx
	movl	$NR_exit, %eax
	int	$0x80
	hlt
1:
	js	9f
	jmp	wait_child
9:
	popl	%ebx
	ret

// int g32_fork_exec(const char* path, char* const* argv): fork; the child execs path, the parent returns the child's
// wait status
	.globl g32_fork_exec
g32_fork_exec:
	pushl	%ebx
	movl	$NR_fork, %eax
	int	$0x80
	testl	%eax, %eax
	jnz	1f
	movl	8(%esp), %ebx
	movl	12(%esp), %ecx
	xorl	%edx, %edx
	movl	$NR_execve, %eax
	int	$0x80
	movl	$127, %ebx
	movl	$NR_exit, %eax
	int	$0x80
	hlt
1:
	js	9f
	jmp	wait_child
9:
	popl	%ebx
	ret

// int g32_fork64(uint32_t (*fork_stub)(uint32_t), uint32_t code): forks through a 64-bit call into mldr; the child
// comes back into this 32-bit code and exits with code + the stub's 0
	.globl g32_fork64
g32_fork64:
	pushl	%ebx
	subl	$8, %esp
	pushl	$0
	call	*20(%esp)
	addl	$12, %esp
	testl	%eax, %eax
	jnz	1f
	movl	12(%esp), %ebx
	movl	$NR_exit, %eax
	int	$0x80
	hlt
1:
	js	9f
	jmp	wait_child
9:
	popl	%ebx
	ret

// the parent half of the fork tests: %eax is the child's pid, %ebx is saved on the stack; returns the wait status
wait_child:
	subl	$4, %esp
	movl	%eax, %ebx
	movl	%esp, %ecx
	xorl	%edx, %edx
	movl	$NR_waitpid, %eax
	int	$0x80
	testl	%eax, %eax
	js	1f
	movl	(%esp), %eax
1:
	addl	$4, %esp
	popl	%ebx
	ret

// int g32_native_signal(void): installs an ia32 SIGUSR1 handler through the kernel's compat rt_sigaction, raises the
// signal and returns what the handler stored (1)
	.globl g32_native_signal
g32_native_signal:
	pushl	%ebx
	pushl	%esi
	movl	$0, g32_flag
	subl	$20, %esp
	movl	$g32_flag_handler, 0(%esp)	// sa_handler
	movl	$0x04000004, 4(%esp)		// SA_RESTORER | SA_SIGINFO
	movl	$g32_restorer, 8(%esp)		// sa_restorer
	movl	$0, 12(%esp)			// sa_mask
	movl	$0, 16(%esp)
	movl	$10, %ebx			// SIGUSR1
	movl	%esp, %ecx
	xorl	%edx, %edx
	movl	$8, %esi
	movl	$NR_rt_sigaction, %eax
	int	$0x80
	addl	$20, %esp
	testl	%eax, %eax
	jnz	9f
	movl	$NR_getpid, %eax
	int	$0x80
	movl	%eax, %ebx
	movl	$10, %ecx
	movl	$NR_kill, %eax
	int	$0x80
	testl	%eax, %eax
	jnz	9f
	movl	g32_flag, %eax
9:
	popl	%esi
	popl	%ebx
	ret

g32_flag_handler:
	movl	4(%esp), %eax
	cmpl	$10, %eax
	jne	1f
	movl	%cs, %eax
	cmpl	$0x23, %eax
	jne	1f
	movl	$1, g32_flag
1:
	ret

g32_restorer:
	movl	$NR_rt_sigreturn, %eax
	int	$0x80
	hlt

// void g32_spin(volatile uint32_t* flag): waits for *flag to become non-zero
	.globl g32_spin
g32_spin:
	movl	4(%esp), %ecx
1:
	pause
	cmpl	$0, (%ecx)
	je	1b
	ret

// The guest handler the 64-bit SIGALRM handler of the test redirects to: g32_alrm_handler(sig, frame) stores sig and
// its %cs in the frame (struct sigframe32: seen_sig, seen_cs) and returns to the routed sigreturn stub the frame
// builder put below its arguments.
	.globl g32_alrm_handler
g32_alrm_handler:
	movl	8(%esp), %ecx
	movl	4(%esp), %eax
	movl	%eax, 12(%ecx)
	movl	%cs, %eax
	movl	%eax, 16(%ecx)
	ret

// uint32_t g32_deferred_signal(uint32_t stub): installs an ia32 SIGUSR2 handler through int $0x80 rt_sigaction and
// calls the stub, whose 64-bit code sends SIGUSR2 to the thread; returns the stub's result (whether the signal waited)
// times 100 plus the signal number the handler stored, with its %cs checked (12)
	.globl g32_deferred_signal
g32_deferred_signal:
	pushl	%ebx
	pushl	%esi
	movl	$0, g32_flag
	subl	$20, %esp
	movl	$g32_sig_handler, 0(%esp)
	movl	$0x04000004, 4(%esp)		// SA_RESTORER | SA_SIGINFO
	movl	$g32_restorer, 8(%esp)
	movl	$0, 12(%esp)
	movl	$0, 16(%esp)
	movl	$12, %ebx			// SIGUSR2
	movl	%esp, %ecx
	xorl	%edx, %edx
	movl	$8, %esi
	movl	$NR_rt_sigaction, %eax
	int	$0x80
	addl	$20, %esp
	testl	%eax, %eax
	jnz	9f
	call	*12(%esp)
	imull	$100, %eax
	addl	g32_flag, %eax
9:
	popl	%esi
	popl	%ebx
	ret

g32_sig_handler:
	movl	%cs, %eax
	cmpl	$0x23, %eax
	jne	1f
	movl	4(%esp), %eax
	movl	%eax, g32_flag
1:
	ret

// uint32_t g32_sigmask(uint32_t stub): calls the stub, then returns the low word of the thread's signal mask
	.globl g32_sigmask
g32_sigmask:
	pushl	%ebx
	pushl	%esi
	call	*12(%esp)
	subl	$8, %esp
	movl	$0, %ebx			// SIG_BLOCK, with no set: reads the mask
	xorl	%ecx, %ecx
	movl	%esp, %edx
	movl	$8, %esi
	movl	$NR_rt_sigprocmask, %eax
	int	$0x80
	testl	%eax, %eax
	jnz	1f
	movl	0(%esp), %eax
	jmp	2f
1:
	movl	$0xffffffff, %eax
2:
	addl	$8, %esp
	popl	%esi
	popl	%ebx
	ret

	.data
	.globl g32_flag
g32_flag:
	.long 0

	.section .note.GNU-stack,"",%progbits

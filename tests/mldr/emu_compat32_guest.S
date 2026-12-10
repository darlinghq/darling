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
#define NR_gettid       224
#define NR_tgkill       270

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
// What Darling's i386 libsystem_kernel does for the Darwin TSD: set_thread_area, then %gs. Stores magic at %gs:0,
// calls the stub (into 64-bit code, which needs its own FS base) with magic, and returns the stub's result plus
// what %gs:0 holds afterwards (the stub must have left %gs to the guest); -errno if set_thread_area fails.
	.globl g32_tsd_call
g32_tsd_call:
	pushl	%ebx
	movl	8(%esp), %ecx
	movl	12(%esp), %edx
	call	set_tls_entry
	cmpl	$-4096, %eax
	ja	9f
	movl	%eax, %gs
	movl	20(%esp), %eax
	movl	%eax, %gs:0
	subl	$12, %esp
	pushl	%eax
	call	*16+16(%esp)
	addl	$16, %esp
	addl	%gs:0, %eax
9:
	popl	%ebx
	ret

// uint32_t g32_fs_base(void): %fs:0, the backend's thread block in guest code
	.globl g32_fs_base
g32_fs_base:
	movl	%fs:0, %eax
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
// returns how many times %gs:0 did not hold magic afterwards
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
	movl	%gs:0, %eax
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

// int32_t g32_install(int32_t (*sigsys)(...), uint32_t sig, uint32_t handler): a SA_SIGINFO handler for sig through
// the routed rt_sigaction
	.globl g32_install
g32_install:
	subl	$60, %esp
	movl	72(%esp), %eax
	movl	%eax, 32(%esp)			// sa_handler
	movl	$4, 36(%esp)			// SA_SIGINFO
	movl	$0, 40(%esp)			// sa_restorer
	movl	$0, 44(%esp)			// sa_mask
	movl	$0, 48(%esp)
	movl	$NR_rt_sigaction, 0(%esp)
	movl	68(%esp), %eax
	movl	%eax, 4(%esp)
	leal	32(%esp), %eax
	movl	%eax, 8(%esp)
	movl	$0, 12(%esp)
	movl	$8, 16(%esp)
	call	*64(%esp)
	addl	$60, %esp
	ret

// A SA_SIGINFO handler: stores sig in g32_flag if it runs in compatibility mode and its siginfo names sig
	.globl g32_info_handler
g32_info_handler:
	movl	%cs, %eax
	cmpl	$0x23, %eax
	jne	1f
	movl	8(%esp), %ecx
	movl	(%ecx), %eax
	cmpl	4(%esp), %eax
	jne	1f
	movl	%eax, g32_flag
1:
	ret

// Sends signal %edx to the calling thread with int $0x80 tgkill; returns its result
raise_self:
	pushl	%ebx
	pushl	%edx
	movl	$NR_getpid, %eax
	int	$0x80
	movl	%eax, %ebx
	movl	$NR_gettid, %eax
	int	$0x80
	movl	%eax, %ecx
	popl	%edx
	movl	$NR_tgkill, %eax
	int	$0x80
	popl	%ebx
	ret

// uint32_t g32_routed_signal(sigsys): installs g32_info_handler for SIGUSR1 through the stub, raises SIGUSR1 and returns
// what the handler stored
	.globl g32_routed_signal
g32_routed_signal:
	subl	$16, %esp
	movl	$0, g32_flag
	pushl	$g32_info_handler
	pushl	$10
	pushl	28(%esp)
	call	g32_install
	addl	$12, %esp
	testl	%eax, %eax
	jnz	9f
	movl	$10, %edx
	call	raise_self
	testl	%eax, %eax
	jnz	9f
	movl	g32_flag, %eax
9:
	addl	$16, %esp
	ret

// uint32_t g32_deferred_signal(sigsys, raise): installs g32_info_handler for SIGUSR2 and calls `raise`, whose 64-bit
// code sends SIGUSR2 to the thread; returns raise's result (whether the signal waited) times 100 plus what the handler
// stored
	.globl g32_deferred_signal
g32_deferred_signal:
	subl	$16, %esp
	movl	$0, g32_flag
	pushl	$g32_info_handler
	pushl	$12
	pushl	28(%esp)
	call	g32_install
	addl	$12, %esp
	testl	%eax, %eax
	jnz	9f
	call	*24(%esp)
	imull	$100, %eax
	addl	g32_flag, %eax
9:
	addl	$16, %esp
	ret

// uint32_t g32_routed_mask(sigsys): with g32_info_handler for SIGUSR1, blocks SIGUSR1 through the routed rt_sigprocmask,
// raises it, then sets the old mask again. Returns 1 if the handler did not run while blocked, + 2 if the old mask did
// not have SIGUSR1, + 4 if the handler ran once unblocked.
	.globl g32_routed_mask
g32_routed_mask:
	pushl	%esi
	subl	$40, %esp			// 0..19 arguments, 20 set, 28 old
	movl	$0, g32_flag
	pushl	$g32_info_handler
	pushl	$10
	pushl	56(%esp)
	call	g32_install
	addl	$12, %esp
	xorl	%esi, %esi
	movl	$(1 << 9), 20(%esp)		// SIGUSR1
	movl	$0, 24(%esp)
	movl	$NR_rt_sigprocmask, 0(%esp)
	movl	$0, 4(%esp)			// SIG_BLOCK
	leal	20(%esp), %eax
	movl	%eax, 8(%esp)
	leal	28(%esp), %eax
	movl	%eax, 12(%esp)
	movl	$8, 16(%esp)
	call	*48(%esp)
	testl	%eax, %eax
	jnz	9f
	movl	$10, %edx
	call	raise_self
	cmpl	$0, g32_flag
	jne	1f
	orl	$1, %esi
1:
	testl	$(1 << 9), 28(%esp)
	jnz	2f
	orl	$2, %esi
2:
	movl	$NR_rt_sigprocmask, 0(%esp)
	movl	$2, 4(%esp)			// SIG_SETMASK
	leal	28(%esp), %eax
	movl	%eax, 8(%esp)
	movl	$0, 12(%esp)
	movl	$8, 16(%esp)
	call	*48(%esp)
	cmpl	$10, g32_flag
	jne	9f
	orl	$4, %esi
9:
	movl	%esi, %eax
	addl	$40, %esp
	popl	%esi
	ret

// uint32_t g32_escape(escape, depth): calls `escape`, whose 64-bit code calls g32_jump_out in guest code; that jumps
// back into this frame (a longjmp out of a callback) and returns what `depth` returns
	.globl g32_escape
g32_escape:
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	pushl	%ebp
	movl	%esp, g32_jmp_esp
	subl	$12, %esp
	call	*32(%esp)
	addl	$12, %esp
	movl	$0xdead, %eax
	jmp	2f
	.globl g32_jump_out
g32_jump_out:
	movl	g32_jmp_esp, %esp
	subl	$12, %esp
	call	*36(%esp)
	addl	$12, %esp
2:
	popl	%ebp
	popl	%edi
	popl	%esi
	popl	%ebx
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

// uint32_t g32_framed_call(uint32_t (*fn)(uint32_t), uint32_t arg, uint32_t* ebp_out): fn(arg), called from a frame
// of its own, whose ebp it stores at *ebp_out. g32_framed_call_ret is the return address of that call.
	.globl g32_framed_call
	.globl g32_framed_call_ret
g32_framed_call:
	pushl	%ebp
	movl	%esp, %ebp
	subl	$4, %esp
	movl	16(%ebp), %eax
	movl	%ebp, (%eax)
	pushl	12(%ebp)
	call	*8(%ebp)
g32_framed_call_ret:
	movl	%ebp, %esp
	popl	%ebp
	ret

// void g32_frame_record(uint32_t* out): out[0] is the ebp it is entered with, out[1] and out[2] the two words there
// (the frame record of its caller: the caller's ebp and return address), if ebp is not 0
	.globl g32_frame_record
g32_frame_record:
	movl	4(%esp), %eax
	movl	%ebp, (%eax)
	testl	%ebp, %ebp
	jz	1f
	movl	(%ebp), %ecx
	movl	%ecx, 4(%eax)
	movl	4(%ebp), %ecx
	movl	%ecx, 8(%eax)
1:
	ret

	.data
	.globl g32_flag
g32_flag:
	.long 0
g32_jmp_esp:
	.long 0

	.section .note.GNU-stack,"",%progbits

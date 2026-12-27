// SPDX-License-Identifier: GPL-3.0-only
// Private libSystem.B.dylib: raw BSD syscall stubs, no dependencies. Syscall number in x16,
// `svc #0x80`; on failure the kernel sets the carry flag (b.cs) and returns errno in x0.
.text
.set VRAW, 0
.macro STUB name, num
.if VRAW
.private_extern _vraw_\name
.p2align 2
_vraw_\name:
.else
.globl _\name
.p2align 2
_\name:
.endif
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

// STUBV: variadic call, the arm64 Darwin ABI puts every variadic argument on the stack, so the
// kernel's argument register \reg is loaded from [sp] (junk, ignored by the kernel, if not passed).
.macro STUBV name, num, reg
.if VRAW
.private_extern _vraw_\name
.p2align 2
_vraw_\name:
.else
.globl _\name
.p2align 2
_\name:
.endif
	ldr \reg, [sp]
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

// STUBC: as STUB, but the kernel's argument register \reg is a constant the C prototype lacks.
.macro STUBC name, num, reg, val
.globl _\name
.p2align 2
_\name:
	mov \reg, #\val
	mov x16, #\num
	svc #0x80
	b.cs Lseterr
	ret
.endm

STUB write, 4
STUB getpid, 20
// exit() is in libsystem_dyld.c: it runs the atexit handlers, then this call
STUB _exit, 1
STUB read, 3
.set VRAW, 1
STUBV open, 5, x2
STUBV openat, 463, x3
.set VRAW, 0
STUB close, 6
.set VRAW, 1
STUB unlink, 10
STUB chdir, 12
STUB readlink, 58
STUB rename, 128
STUB mkdir, 136
STUB rmdir, 137
.set VRAW, 0
STUB getuid, 24
STUB geteuid, 25
.set VRAW, 1
STUB access, 33
.set VRAW, 0
STUBC kill, 37, x2, 1
STUB getppid, 39
STUB dup, 41
STUB getegid, 43
STUB getgid, 47
STUBV ioctl, 54, x2
STUB munmap, 73
STUB mprotect, 74
STUB madvise, 75
STUB dup2, 90
.set VRAW, 1
STUBV fcntl, 92, x2
.set VRAW, 0
STUBC gettimeofday, 116, x2, 0
STUB pread, 153
STUB pwrite, 154
STUB lseek, 199
// ftruncate and issetugid are the x86_64 libSystem's wrappers (libsystem_x86_64.s on macos/x86_64-libc, 6793113ae8): same BSD numbers, the
// arm64 convention is the same carry-flag errno return. _Exit is the exit syscall without the atexit handlers.
STUB ftruncate, 201
STUB issetugid, 327
STUB fsync, 95
STUB _Exit, 1
STUB sysctl, 202
.set VRAW, 1
STUB stat, 338   // the 144-byte struct stat (64-bit inode), the layout the host uses on arm64
.set VRAW, 0
STUB fstat, 339
.set VRAW, 1
STUB lstat, 340
.set VRAW, 0
STUB kevent_qos, 374
STUBV guarded_open_np, 441, x4
STUB guarded_close_np, 442
STUB guarded_kqueue_np, 443
STUB __ulock_wait, 515
STUB __ulock_wake, 516
STUB __bsdthread_ctl, 478
STUB __kqueue_workloop_ctl, 530

// int sigsuspend(const sigset_t *mask): XNU takes the 32-bit mask by value in x0.
.globl _sigsuspend
.p2align 2
_sigsuspend:
	ldr w0, [x0]
	mov x16, #111
	svc #0x80
	b.cs Lseterr
	ret

// int pthread_sigmask(int how, const sigset_t *set, sigset_t *oset): returns 0 or positive errno, never sets errno.
.globl _pthread_sigmask
.p2align 2
_pthread_sigmask:
	mov x16, #329
	svc #0x80
	b.cs 1f
	mov x0, #0
1:	ret

// mmap: length 0 is EINVAL (libc checks it, the kernel returns 0), then the raw call.
.globl _mmap
.p2align 2
_mmap:
	cbnz x1, 1f
	mov x0, #22
	b Lseterr
1:	mov x16, #197
	svc #0x80
	b.cs Lseterr
	ret

// int pipe(int fds[2]): the kernel returns both descriptors, in x0 and x1.
.globl _pipe
.p2align 2
_pipe:
	mov x2, x0
	mov x16, #42
	svc #0x80
	b.cs Lseterr
	stp w0, w1, [x2]
	mov x0, #0
	ret

// int sched_yield(void): Mach trap swtch_pri(0) (x16 negative, no carry flag); result is always 0.
.globl _sched_yield
.p2align 2
_sched_yield:
	mov x0, #0
	mov x16, #-59
	svc #0x80
	mov x0, #0
	ret

// char *getcwd(char *buf, size_t size): open("."), fcntl(F_GETPATH) into a local 1024-byte
// buffer, close, copy out. NULL buf (libc would allocate) and size 0 are EINVAL; short size ERANGE.
.globl _getcwd
.p2align 2
_getcwd:
	cbz x0, Lgetcwd_inval
	cbz x1, Lgetcwd_inval
	sub sp, sp, #1088
	stp x29, x30, [sp]
	stp x19, x20, [sp, #16]
	stp x21, x22, [sp, #32]
	str x23, [sp, #48]
	mov x19, x0
	mov x20, x1
	adrp x0, Ldot@PAGE
	add x0, x0, Ldot@PAGEOFF
	mov x1, #0
	mov x16, #5
	svc #0x80
	b.cs Lgetcwd_fail
	mov x21, x0
	add x2, sp, #64
	mov x1, #50
	mov x16, #92
	svc #0x80
	cset w22, cs
	mov x23, x0
	mov x0, x21
	mov x16, #6
	svc #0x80
	cbz w22, 1f
	mov x0, x23
	b Lgetcwd_fail
1:	add x0, sp, #64
	bl _libsystem_vchroot_strip
	add x1, sp, #64
	mov x2, #0
2:	ldrb w3, [x1, x2]
	add x2, x2, #1
	cbnz w3, 2b
	cmp x2, x20
	b.hi Lgetcwd_range
	mov x3, #0
3:	ldrb w4, [x1, x3]
	strb w4, [x19, x3]
	add x3, x3, #1
	cmp x3, x2
	b.lo 3b
	mov x0, x19
	b Lgetcwd_out
Lgetcwd_range:
	mov x0, #34
Lgetcwd_fail:
	bl Lseterr
	mov x0, #0
Lgetcwd_out:
	ldp x29, x30, [sp]
	ldp x19, x20, [sp, #16]
	ldp x21, x22, [sp, #32]
	ldr x23, [sp, #48]
	add sp, sp, #1088
	ret
Lgetcwd_inval:
	str x30, [sp, #-16]!
	mov x0, #22
	bl Lseterr
	mov x0, #0
	ldr x30, [sp], #16
	ret


// select(0,0,0,0,&tv) as a sleep: usec = nsec / 1000, nsec >= 1e9 (unsigned) is EINVAL; `rem`
// is never written and a NULL `req` faults.
.globl _nanosleep
.p2align 2
_nanosleep:
	ldp x2, x3, [x0]
	mov x4, #0xca00
	movk x4, #0x3b9a, lsl #16
	cmp x3, x4
	b.hs Lnsec_bad
	sub sp, sp, #16
	mov x4, #1000
	udiv x3, x3, x4
	stp x2, x3, [sp]
	mov x4, sp
	mov x0, #0
	mov x1, #0
	mov x2, #0
	mov x3, #0
	mov x16, #93
	svc #0x80
	add sp, sp, #16  // does not touch the carry flag
	b.cs Lseterr
	mov x0, #0
	ret
Lnsec_bad:
	mov x0, #22
	b Lseterr

// Entered from a stub helper with the (offset, cache) pair on the stack. Spills every argument register, asks the
// resolver for the target, reloads them and jumps. A null resolver pointer faults at the call.
.globl dyld_stub_binder
.p2align 2
dyld_stub_binder:
	sub sp, sp, #224
	stp x29, x30, [sp]
	mov x29, sp
	str x8, [sp, #208]
	stp x0, x1, [sp, #144]
	stp x2, x3, [sp, #160]
	stp x4, x5, [sp, #176]
	stp x6, x7, [sp, #192]
	stp q0, q1, [sp, #16]
	stp q2, q3, [sp, #48]
	stp q4, q5, [sp, #80]
	stp q6, q7, [sp, #112]
	ldp x1, x0, [sp, #224]
	adrp x10, _libsystem_fast_stub_entry@PAGE
	ldr x10, [x10, _libsystem_fast_stub_entry@PAGEOFF]
	blr x10
	mov x17, x0
	ldp q0, q1, [sp, #16]
	ldp q2, q3, [sp, #48]
	ldp q4, q5, [sp, #80]
	ldp q6, q7, [sp, #112]
	ldp x0, x1, [sp, #144]
	ldp x2, x3, [sp, #160]
	ldp x4, x5, [sp, #176]
	ldp x6, x7, [sp, #192]
	ldr x8, [sp, #208]
	ldp x29, x30, [sp]
	add sp, sp, #240
	br x17

// ___chkstk_darwin: the compiler's stack probe for frames over 4 KiB. x9 is the frame size; touch each page below sp down to
// sp - x9 in order (a guard page is hit by the first untouched page), clobbering only x16 and x17.
.globl ___chkstk_darwin
.p2align 2
___chkstk_darwin:
	mov x16, sp
	mov x17, x9
1:	cmp x17, #0x1000
	b.ls 2f
	sub x16, x16, #0x1000
	ldr xzr, [x16]
	sub x17, x17, #0x1000
	b 1b
2:	sub x16, x16, x17
	ldr xzr, [x16]
	ret

// Error tail: errno = x0, return -1 (libsystem_thread.c keeps errno per thread).
.p2align 2
Lseterr:
	b _libsystem_set_errno

// int *__error(void): the address of the calling thread's errno
.globl ___error
.p2align 2
___error:
	b _libsystem_errno_ptr

.cstring
Ldot:
	.asciz "."

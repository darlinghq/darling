#if defined(__x86_64__) || defined(__i386__)

#if defined(__x86_64__)

.macro trampoline_enter
pushq %rbp
movq %rsp, %rbp

# Align the stack
andq $$~15, %rsp
# There's an odd number of pushq's below
subq $$8, %rsp

# Re-push possible 7th and 8th arg
movq 40(%rbp), %r11
pushq %r11
movq 32(%rbp), %r11
pushq %r11

# Push args from 1st to 6th
pushq %r9
pushq %r8
pushq %rcx
pushq %rdx
pushq %rsi
pushq %rdi
pushq %rax

# Pass the syscall num and the pointer
# to the on-stack buffer as arguments
movq %rax, %rdi
leaq 8(%rsp), %rsi
.endmacro

.macro trampoline_leave
# Read back the registers
popq %rax
popq %rdi
popq %rsi
popq %rdx
popq %rcx
popq %r8
popq %r9
leave
ret
.endmacro

#elif defined(__i386__)

.macro trampoline_enter
pushl %ebp
movl %esp, %ebp

# the second result register: pipe() and calls with a 64-bit result use it
pushl %edx

# align the stack
andl $$~15, %esp

#define copy_arg(off) \
	movl 16+off(%ebp), %ecx ;\
	movl %ecx, -56+off(%esp)

// copy the arguments (same as in syscalls-table.S and darling_mach_syscall.S)
copy_arg(0)
copy_arg(4)
copy_arg(8)
copy_arg(12)
copy_arg(16)
copy_arg(20)
copy_arg(24)
copy_arg(28)
copy_arg(32)
copy_arg(36)
copy_arg(40)
copy_arg(44)
copy_arg(48)
copy_arg(52)

# make space on the stack now for the arguments we just copied
subl $$56, %esp

# push the address of the argument area as the second argument
pushl %esp

# push the call number or return value as the first argument
pushl %eax
.endmacro

.macro trampoline_leave
# restore eax (i.e. the call number or return value)
popl %eax
movl -4(%ebp), %edx
leave
ret
.endmacro

#endif

.private_extern _darling_mach_syscall_entry_trampoline
_darling_mach_syscall_entry_trampoline:
	trampoline_enter
	call _darling_mach_syscall_entry_print
	trampoline_leave

.private_extern _darling_mach_syscall_exit_trampoline
_darling_mach_syscall_exit_trampoline:
	trampoline_enter
	call _darling_mach_syscall_exit_print
	trampoline_leave

.private_extern _darling_bsd_syscall_entry_trampoline
_darling_bsd_syscall_entry_trampoline:
	trampoline_enter
	call _darling_bsd_syscall_entry_print
	trampoline_leave

.private_extern _darling_bsd_syscall_exit_trampoline
_darling_bsd_syscall_exit_trampoline:
	trampoline_enter
	call _darling_bsd_syscall_exit_print
	trampoline_leave

#endif

#if defined(__ppc__)

// libsystem_kernel's PPC dispatchers (xnu, ppc_dispatch.h) reach these through the four instructions setup_hook()
// writes, with the dispatcher's frame at r1: 8(r1) is free for the return address, and its parameter area at 24(r1)
// stands for r3-r10, followed by the stack arguments it has copied. Storing r3-r10 there gives the callbacks the
// arguments as one array of words.

// The entry trampoline passes (call number, arguments), and keeps r0 (the number) and r3-r10 for the dispatcher
#define ENTRY_TRAMPOLINE(name, print) \
	.private_extern name @\
name: @\
	mflr r12 @\
	stw r12, 8(r1) @\
	stw r3, 24(r1) @\
	stw r4, 28(r1) @\
	stw r5, 32(r1) @\
	stw r6, 36(r1) @\
	stw r7, 40(r1) @\
	stw r8, 44(r1) @\
	stw r9, 48(r1) @\
	stw r10, 52(r1) @\
	stwu r1, -64(r1) @\
	stw r0, 56(r1) @\
	mr r3, r0 @\
	addi r4, r1, 64 + 24 @\
	bl print @\
	lwz r0, 56(r1) @\
	addi r1, r1, 64 @\
	lwz r3, 24(r1) @\
	lwz r4, 28(r1) @\
	lwz r5, 32(r1) @\
	lwz r6, 36(r1) @\
	lwz r7, 40(r1) @\
	lwz r8, 44(r1) @\
	lwz r9, 48(r1) @\
	lwz r10, 52(r1) @\
	lwz r12, 8(r1) @\
	mtlr r12 @\
	blr

// The exit trampoline passes both result registers, and keeps them for the caller
#define EXIT_TRAMPOLINE(name, print) \
	.private_extern name @\
name: @\
	mflr r12 @\
	stw r12, 8(r1) @\
	stwu r1, -64(r1) @\
	stw r3, 56(r1) @\
	stw r4, 60(r1) @\
	bl print @\
	lwz r3, 56(r1) @\
	lwz r4, 60(r1) @\
	addi r1, r1, 64 @\
	lwz r12, 8(r1) @\
	mtlr r12 @\
	blr

	.text
	.align 2

ENTRY_TRAMPOLINE(_darling_mach_syscall_entry_trampoline, _darling_mach_syscall_entry_print)
EXIT_TRAMPOLINE(_darling_mach_syscall_exit_trampoline, _darling_mach_syscall_exit_print)
ENTRY_TRAMPOLINE(_darling_bsd_syscall_entry_trampoline, _darling_bsd_syscall_entry_print)
EXIT_TRAMPOLINE(_darling_bsd_syscall_exit_trampoline, _darling_bsd_syscall_exit_print)

#endif

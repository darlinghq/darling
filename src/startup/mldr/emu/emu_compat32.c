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

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_compat32.h"
#include "emu_guest_alloc32.h"
#include <errno.h>
#include <pthread.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <asm/ldt.h>
#include <asm/prctl.h>

#if !defined(__x86_64__)
#error "the compatibility-mode backend runs i386 code on x86_64 hosts only"
#endif

#ifndef HWCAP2_FSGSBASE
#define HWCAP2_FSGSBASE (1 << 1)
#endif

// The user code segments the Linux x86 GDT always has: __USER32_CS for compatibility mode. The 64-bit code segment and
// the flat data segment are read from %cs and %ss at startup.
#define USER32_CS 0x23

// A thread's block: below 4 GiB, because it is the base of the thread's %fs descriptor. The first members are read by
// the mode switches (emu_compat32_x86_64.S).
struct emu_compat32_thread {
	uint64_t self;              // its own address, read as %fs:0
	uint64_t host_fs;           // the C library's FS base of this thread
	uint64_t host_rsp;          // the host stack of the innermost emu_compat32_enter
	uint32_t guest_esp;         // the guest's esp in the innermost call into mldr, 0 outside of one
	uint16_t block_sel;         // the selector of the thread's %fs descriptor, whose base is this block
	uint16_t pad0;
	uint32_t ret_eax;           // the result of a call into mldr
	uint32_t ret_edx;
	uint8_t ret_x87;            // the result is a double, for ST(0)
	uint8_t pad1[7];
	uint64_t fpu_ret;
	uint64_t guest_mask;        // the guest's signal mask while the thread runs 64-bit code
	uint64_t host_set;          // the signals blocked in 64-bit code (HOST_BLOCKED)
	uint8_t call_fp[8];         // far pointer (m16:32) to the call gate
	uint8_t exit_fp[8];         // far pointer to the exit gate
	bool guest_mask_set;        // guest_mask holds the guest's mask

	emu_syscall32_cb_t syscall_cb;
	uint32_t callback_stack_top;
	bool unwind_armed;
	jmp_buf unwind;
	struct user_desc desc;      // for set_thread_area, which reads it below 4 GiB when issued through int $0x80
	void* mapping;
	size_t mapping_size;
};

_Static_assert(offsetof(struct emu_compat32_thread, self) == 0, "T_SELF");
_Static_assert(offsetof(struct emu_compat32_thread, host_fs) == 8, "T_HOST_FS");
_Static_assert(offsetof(struct emu_compat32_thread, host_rsp) == 16, "T_HOST_RSP");
_Static_assert(offsetof(struct emu_compat32_thread, guest_esp) == 24, "T_GUEST_ESP");
_Static_assert(offsetof(struct emu_compat32_thread, block_sel) == 28, "T_BLOCK_SEL");
_Static_assert(offsetof(struct emu_compat32_thread, ret_eax) == 32, "T_RET_EAX");
_Static_assert(offsetof(struct emu_compat32_thread, ret_edx) == 36, "T_RET_EDX");
_Static_assert(offsetof(struct emu_compat32_thread, ret_x87) == 40, "T_RET_X87");
_Static_assert(offsetof(struct emu_compat32_thread, fpu_ret) == 48, "T_FPU_RET");
_Static_assert(offsetof(struct emu_compat32_thread, guest_mask) == 56, "T_GUEST_MASK");
_Static_assert(offsetof(struct emu_compat32_thread, host_set) == 64, "T_HOST_SET");
_Static_assert(offsetof(struct emu_compat32_thread, call_fp) == 72, "T_CALL_FP");
_Static_assert(offsetof(struct emu_compat32_thread, exit_fp) == 80, "T_EXIT_FP");
_Static_assert(offsetof(struct emu_compat32_regs, esp) == 28 && offsetof(struct emu_compat32_regs, eflags) == 36,
	"the register offsets of emu_compat32_x86_64.S");

// Read by emu_compat32_x86_64.S.
__attribute__((visibility("hidden"))) uint8_t emu_compat32_have_fsgsbase;
__attribute__((visibility("hidden"))) uint16_t emu_compat32_code32_sel = USER32_CS;
__attribute__((visibility("hidden"))) uint16_t emu_compat32_data_sel;
__attribute__((visibility("hidden"))) uint32_t emu_compat32_enter_eip;

// The 32-bit code of the gate page (emu_compat32_x86_64.S).
extern const uint8_t emu_compat32_gates32[], emu_compat32_gates32_call[], emu_compat32_gates32_enter[],
	emu_compat32_gates32_return[], emu_compat32_gates32_end[];

// What a guest thread's 64-bit code runs with blocked, besides the guest's own mask: every signal but those a fault
// raises (which cannot wait) and SIGKILL and SIGSTOP (which cannot be blocked). A handler the guest installed
// through int $0x80 gets an i386 frame, which the kernel would build on the host's stack and return from in 32-bit
// code; such signals wait until the thread is back in guest code. Signals 32 and 33, which the C library keeps for
// itself (cancellation, set*id), are blocked in guest code as well: their 64-bit handlers would run with the
// backend's %fs instead of the C library's. Nothing in mldr cancels threads or calls set*id.
#define SIGBIT(n) (1ULL << ((n) - 1))
#define HOST_BLOCKED (~(SIGBIT(SIGSEGV) | SIGBIT(SIGBUS) | SIGBIT(SIGILL) | SIGBIT(SIGFPE) | SIGBIT(SIGTRAP) | \
	SIGBIT(SIGSYS) | SIGBIT(SIGKILL) | SIGBIT(SIGSTOP)))
#define LIBC_INTERNAL_SIGNALS (SIGBIT(32) | SIGBIT(33))

int emu_compat32_enter(struct emu_compat32_thread* t, struct emu_compat32_regs* regs) __attribute__((visibility("hidden")));
void emu_compat32_resume_regs(struct emu_compat32_thread* t, const struct emu_compat32_regs* regs)
	__attribute__((visibility("hidden"), noreturn));
void emu_compat32_exit_entry(void) __attribute__((visibility("hidden")));
void emu_compat32_call_entry(void) __attribute__((visibility("hidden")));
void emu_compat32_dispatch(struct emu_compat32_thread* t, uint32_t nr, uint32_t guest_esp)
	__attribute__((visibility("hidden")));

// The gate page, below 4 GiB, read-only and executable:
//   0   call gate (64-bit code): movabs $emu_compat32_call_entry, %r11; jmp *%r11
//   16  exit gate (64-bit code): movabs $emu_compat32_exit_entry, %r11; jmp *%r11
//   32  the address of the call trampoline, which the stubs call through
//   64  the 32-bit trampolines (emu_compat32_gates32): call, enter and return
#define GATE_CALL     0
#define GATE_EXIT     16
#define GATE_CALL_PTR 32
#define GATE_CODE32   64

static pthread_once_t g_init_once = PTHREAD_ONCE_INIT;
static uint32_t g_gate_page;
static uint32_t g_gate_return;
static uint16_t g_code64_sel;
static int g_block_entry = -1;
static pthread_key_t g_thread_key;
static __thread struct emu_compat32_thread* t_block;

#define CALLBACK_STACK_SIZE (128 * 1024)

static void write_abs_jump(uint8_t* p, const void* target)
{
	const uint64_t addr = (uint64_t)(uintptr_t)target;
	p[0] = 0x49; p[1] = 0xbb;              // movabs $target, %r11
	memcpy(&p[2], &addr, 8);
	p[10] = 0x41; p[11] = 0xff; p[12] = 0xe3; // jmp *%r11
	p[13] = p[14] = p[15] = 0xcc;
}

static void write_far_pointer(uint8_t* p, uint32_t offset, uint16_t sel)
{
	memcpy(&p[0], &offset, 4);
	memcpy(&p[4], &sel, 2);
	p[6] = p[7] = 0;
}

static void free_thread_block(void* p)
{
	struct emu_compat32_thread* t = p;
	if (t_block == t)
		t_block = NULL;
	emu_guest32_host_munmap(t->mapping, t->mapping_size);
}

static void init_once(void)
{
	uint16_t cs, ss;
	__asm__ volatile("movw %%cs, %0" : "=r"(cs));
	__asm__ volatile("movw %%ss, %0" : "=r"(ss));
	g_code64_sel = cs;
	emu_compat32_data_sel = ss;
	emu_compat32_have_fsgsbase = (getauxval(AT_HWCAP2) & HWCAP2_FSGSBASE) != 0;

	if (pthread_key_create(&g_thread_key, free_thread_block) != 0) {
		fprintf(stderr, "mldr: cannot create the key of the i386 thread blocks\n");
		abort();
	}

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	uint8_t* gates = emu_guest32_host_mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (gates == MAP_FAILED) {
		fprintf(stderr, "mldr: cannot map the i386 mode-switch gates below 4 GiB: %s\n", strerror(errno));
		abort();
	}
	memset(gates, 0xcc, page);
	const uint32_t base = (uint32_t)(uintptr_t)gates;
	write_abs_jump(gates + GATE_CALL, (const void*)emu_compat32_call_entry);
	write_abs_jump(gates + GATE_EXIT, (const void*)emu_compat32_exit_entry);
	const size_t code32_size = (size_t)(emu_compat32_gates32_end - emu_compat32_gates32);
	if (GATE_CODE32 + code32_size > page) {
		fprintf(stderr, "mldr: the i386 mode-switch trampolines do not fit a page\n");
		abort();
	}
	memcpy(gates + GATE_CODE32, emu_compat32_gates32, code32_size);
	const uint32_t call32 = base + GATE_CODE32 + (uint32_t)(emu_compat32_gates32_call - emu_compat32_gates32);
	memcpy(gates + GATE_CALL_PTR, &call32, 4);
	emu_compat32_enter_eip = base + GATE_CODE32 + (uint32_t)(emu_compat32_gates32_enter - emu_compat32_gates32);
	g_gate_return = base + GATE_CODE32 + (uint32_t)(emu_compat32_gates32_return - emu_compat32_gates32);
	if (mprotect(gates, page, PROT_READ | PROT_EXEC) != 0) {
		fprintf(stderr, "mldr: cannot make the i386 mode-switch gates executable: %s\n", strerror(errno));
		abort();
	}
	g_gate_page = base;
}

void emu_compat32_set_use_fsgsbase(bool use)
{
	pthread_once(&g_init_once, init_once);
	emu_compat32_have_fsgsbase = use && (getauxval(AT_HWCAP2) & HWCAP2_FSGSBASE) != 0;
}

void emu_compat32_write_stub(uint8_t* dst, uint32_t nr)
{
	pthread_once(&g_init_once, init_once);
	const uint32_t call_ptr = g_gate_page + GATE_CALL_PTR;
	dst[0] = 0xb8;                       // movl $nr, %eax
	memcpy(&dst[1], &nr, 4);
	dst[5] = 0xff; dst[6] = 0x15;        // call *abs32
	memcpy(&dst[7], &call_ptr, 4);
	dst[11] = 0xc3;                      // ret
	memset(&dst[12], 0xcc, EMU_COMPAT32_STUB_SIZE - 12);
}

static long set_thread_area_64(struct user_desc* desc)
{
	long ret = syscall(SYS_set_thread_area, desc);
	if (ret == 0 || errno != ENOSYS)
		return ret == 0 ? 0 : -errno;
	// the ia32 entry; the descriptor is below 4 GiB, as the 32-bit pointer it takes must be
	uint32_t eax = 243; // __NR_set_thread_area (i386)
	__asm__ volatile("int $0x80" : "+a"(eax) : "b"((uint32_t)(uintptr_t)desc) : "memory", "cc");
	return (int32_t)eax;
}

// The block of the calling thread, made the first time the thread enters guest code. A thread a guest thread
// created starts with its creator's TLS descriptors (the GDT TLS entries are copied at clone), so this goes by the C
// library's thread-local pointer and not by the descriptor.
static struct emu_compat32_thread* current_thread(void)
{
	if (t_block)
		return t_block;
	pthread_once(&g_init_once, init_once);

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t block_size = (sizeof(struct emu_compat32_thread) + page - 1) & ~(page - 1);
	const size_t size = page + CALLBACK_STACK_SIZE + block_size;
	uint8_t* map = emu_guest32_host_mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (map == MAP_FAILED) {
		fprintf(stderr, "mldr: cannot map an i386 thread block below 4 GiB: %s\n", strerror(errno));
		abort();
	}
	mprotect(map, page, PROT_NONE); // guard below the callback stack

	struct emu_compat32_thread* t = (struct emu_compat32_thread*)(map + page + CALLBACK_STACK_SIZE);
	memset(t, 0, sizeof(*t));
	t->self = (uint64_t)(uintptr_t)t;
	t->callback_stack_top = (uint32_t)(uintptr_t)(map + page + CALLBACK_STACK_SIZE);
	t->host_set = HOST_BLOCKED;
	write_far_pointer(t->call_fp, g_gate_page + GATE_CALL, g_code64_sel);
	write_far_pointer(t->exit_fp, g_gate_page + GATE_EXIT, g_code64_sel);
	t->mapping = map;
	t->mapping_size = size;

	if (emu_compat32_have_fsgsbase) {
		uint64_t fs;
		__asm__ volatile("rdfsbase %0" : "=r"(fs));
		t->host_fs = fs;
	} else if (syscall(SYS_arch_prctl, ARCH_GET_FS, &t->host_fs) != 0) {
		fprintf(stderr, "mldr: cannot read the FS base of a thread: %s\n", strerror(errno));
		abort();
	}

	t->desc.entry_number = (unsigned)__atomic_load_n(&g_block_entry, __ATOMIC_ACQUIRE);
	t->desc.base_addr = (unsigned)(uintptr_t)t;
	t->desc.limit = 0xfffff;
	t->desc.seg_32bit = 1;
	t->desc.limit_in_pages = 1;
	t->desc.useable = 1;
	long ret = set_thread_area_64(&t->desc);
	if (ret != 0) {
		fprintf(stderr, "mldr: cannot set the %%fs descriptor of an i386 thread: %s\n", strerror((int)-ret));
		abort();
	}
	int expected = -1;
	__atomic_compare_exchange_n(&g_block_entry, &expected, (int)t->desc.entry_number, false, __ATOMIC_RELEASE,
		__ATOMIC_RELAXED);
	// loaded into %fs on the way into guest code (emu_compat32_x86_64.S): here it would take the C library's FS base
	t->block_sel = (uint16_t)((t->desc.entry_number << 3) | 3);

	t_block = t;
	pthread_setspecific(g_thread_key, t);
	return t;
}

// The mask guest code starts with on a thread that has not run any: the thread's own (a thread of mldr's starts with
// the guest's signals blocked, and keeps them so in callbacks), with the C library's signals added.
static void ensure_guest_mask(struct emu_compat32_thread* t)
{
	if (t->guest_mask_set)
		return;
	uint64_t current = 0;
	syscall(SYS_rt_sigprocmask, SIG_BLOCK, NULL, &current, sizeof(current));
	t->guest_mask = current | LIBC_INTERNAL_SIGNALS;
	t->guest_mask_set = true;
}

bool emu_compat32_guest_sigmask(uint64_t* mask)
{
	struct emu_compat32_thread* t = t_block;
	if (t == NULL || !t->guest_mask_set)
		return false;
	*mask = t->guest_mask;
	return true;
}

void emu_compat32_set_guest_sigmask(uint64_t mask)
{
	struct emu_compat32_thread* t = current_thread();
	t->guest_mask = mask | LIBC_INTERNAL_SIGNALS;
	t->guest_mask_set = true;
}

void emu_compat32_adopt_guest_sigmask(sigset_t* mask)
{
	uint64_t bits = 0;
	for (int sig = 1; sig <= 64; sig++) {
		if (sigismember(mask, sig) == 1)
			bits |= SIGBIT(sig);
	}
	emu_compat32_set_guest_sigmask(bits);
	for (int sig = 1; sig <= 64; sig++) {
		if ((HOST_BLOCKED & SIGBIT(sig)) && sig != SIGKILL && sig != SIGSTOP)
			sigaddset(mask, sig);
	}
}

void* emu_compat32_current_block(void)
{
	return t_block;
}

void emu_compat32_dispatch(struct emu_compat32_thread* t, uint32_t nr, uint32_t guest_esp)
{
	struct emu_i386_state st;
	memset(&st, 0, sizeof(st));
	st.eax = nr;
	// past the far return address and the call trampoline's return address: the stub's return address, then the
	// arguments
	st.esp = guest_esp + 12;

	t->syscall_cb(&st);

	t->ret_eax = st.eax;
	t->ret_edx = st.edx;
	t->ret_x87 = (st.ret_flags & EMU_I386_RET_X87_F64) != 0;
	t->fpu_ret = st.fpu_ret_bits;

	if (st.unwind_thread && t->unwind_armed)
		longjmp(t->unwind, 1);
}

uint32_t emu_compat32_call(uint32_t fn, const uint32_t* args, size_t nargs, emu_syscall32_cb_t syscall_cb)
{
	struct emu_compat32_thread* t = current_thread();
	if (!t->syscall_cb)
		t->syscall_cb = syscall_cb;

	// Below the frame of the guest's call into mldr we are in, or on the thread's own stack. At the call the
	// stack is 16-byte aligned, as the Darwin i386 ABI wants.
	const uint32_t base = t->guest_esp ? t->guest_esp : t->callback_stack_top;
	uint32_t sp = (uint32_t)((base - 64 - 4 * nargs) & ~15u);
	for (size_t i = 0; i < nargs; i++)
		((uint32_t*)(uintptr_t)sp)[i] = args[i];
	sp -= 4;
	*(uint32_t*)(uintptr_t)sp = g_gate_return;
	ensure_guest_mask(t);

	struct emu_compat32_regs regs;
	memset(&regs, 0, sizeof(regs));
	regs.eip = fn;
	regs.esp = sp;
	regs.eflags = 0x202;
	emu_compat32_enter(t, &regs);
	return regs.eax;
}

int emu_compat32_run(const struct emu_compat32_regs* in, emu_syscall32_cb_t syscall_cb)
{
	struct emu_compat32_thread* t = current_thread();
	ensure_guest_mask(t);
	struct emu_compat32_regs regs = *in;
	t->syscall_cb = syscall_cb;
	t->unwind_armed = true;
	const uint64_t host_rsp = t->host_rsp;
	if (setjmp(t->unwind) != 0) {
		// abandoned: the host frames of the guest's calls are gone
		t->unwind_armed = false;
		t->guest_esp = 0;
		t->host_rsp = host_rsp;
		return 0;
	}
	emu_compat32_enter(t, &regs);
	// the guest's entry function returned to nowhere it was given; nothing to go back to
	fprintf(stderr, "mldr: an i386 thread returned from its entry point\n");
	abort();
}

uint32_t emu_compat32_guest_esp(void)
{
	return t_block ? t_block->guest_esp : 0;
}

void emu_compat32_resume(const struct emu_compat32_regs* regs, uint32_t guest_esp)
{
	struct emu_compat32_thread* t = current_thread();
	struct emu_compat32_regs copy = *regs; // the caller's frame is about to be reused
	t->guest_esp = guest_esp;
	emu_compat32_resume_regs(t, &copy);
}

static sigjmp_buf g_probe_jmp;
static void probe_handler(int sig)
{
	(void)sig;
	siglongjmp(g_probe_jmp, 1);
}

bool emu_compat32_supported(char* why, size_t why_size)
{
	// int $0x80 faults when the kernel has no ia32 syscall entry (ia32_emulation=off, or no CONFIG_IA32_EMULATION).
	struct sigaction sa, old_segv, old_bus;
	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = probe_handler;
	sigemptyset(&sa.sa_mask);
	sigaction(SIGSEGV, &sa, &old_segv);
	sigaction(SIGBUS, &sa, &old_bus);
	bool ok = false;
	if (sigsetjmp(g_probe_jmp, 1) == 0) {
		uint32_t eax = 20; // __NR_getpid (i386)
		__asm__ volatile("int $0x80" : "+a"(eax) :: "memory", "cc");
		ok = (pid_t)eax == getpid();
	}
	sigaction(SIGSEGV, &old_segv, NULL);
	sigaction(SIGBUS, &old_bus, NULL);
	if (!ok && why && why_size)
		snprintf(why, why_size, "the kernel does not run 32-bit system calls (booted with ia32_emulation=off?)");
	return ok;
}

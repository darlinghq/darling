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

#include "emu_compat32_internal.h"
#include "emu_guest_alloc32.h"
#include <errno.h>
#include <fcntl.h>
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
#ifndef AT_MINSIGSTKSZ
#define AT_MINSIGSTKSZ 51
#endif

_Static_assert(offsetof(struct emu_compat32_thread, self) == 0, "T_SELF");
_Static_assert(offsetof(struct emu_compat32_thread, host_fs) == 8, "T_HOST_FS");
_Static_assert(offsetof(struct emu_compat32_thread, host_rsp) == 16, "T_HOST_RSP");
_Static_assert(offsetof(struct emu_compat32_thread, guest_esp) == 24, "T_GUEST_ESP");
_Static_assert(offsetof(struct emu_compat32_thread, block_sel) == 28, "T_BLOCK_SEL");
_Static_assert(offsetof(struct emu_compat32_thread, ret_eax) == 32, "T_RET_EAX");
_Static_assert(offsetof(struct emu_compat32_thread, ret_edx) == 36, "T_RET_EDX");
_Static_assert(offsetof(struct emu_compat32_thread, ret_x87) == 40, "T_RET_X87");
_Static_assert(offsetof(struct emu_compat32_thread, fpu_ret) == 48, "T_FPU_RET");
_Static_assert(offsetof(struct emu_compat32_thread, held) == 56, "T_HELD");
_Static_assert(offsetof(struct emu_compat32_thread, check) == 64, "T_CHECK");
_Static_assert(offsetof(struct emu_compat32_thread, call_fp) == 72, "T_CALL_FP");
_Static_assert(offsetof(struct emu_compat32_thread, exit_fp) == 80, "T_EXIT_FP");
_Static_assert(offsetof(struct emu_compat32_thread, sigreturn_fp) == 88, "T_SIGRETURN_FP");
_Static_assert(offsetof(struct emu_compat32_thread, step) == 96, "T_STEP");
_Static_assert(offsetof(struct emu_compat32_regs, esp) == 28 && offsetof(struct emu_compat32_regs, eflags) == 36,
	"the register offsets of emu_compat32_x86_64.S");

__attribute__((visibility("hidden"))) uint8_t emu_compat32_have_fsgsbase;
__attribute__((visibility("hidden"))) uint16_t emu_compat32_code32_sel = USER32_CS;
__attribute__((visibility("hidden"))) uint16_t emu_compat32_data_sel;
__attribute__((visibility("hidden"))) uint32_t emu_compat32_enter_eip;

// The 32-bit code of the gate page (emu_compat32_x86_64.S).
extern const uint8_t emu_compat32_gates32[], emu_compat32_gates32_call[], emu_compat32_gates32_enter[],
	emu_compat32_gates32_return[], emu_compat32_gates32_sigreturn[], emu_compat32_gates32_end[];

int emu_compat32_enter(struct emu_compat32_thread* t, struct emu_compat32_regs* regs) __attribute__((visibility("hidden")));
void emu_compat32_exit_entry(void) __attribute__((visibility("hidden")));
void emu_compat32_call_entry(void) __attribute__((visibility("hidden")));
void emu_compat32_sigreturn_entry(void) __attribute__((visibility("hidden")));
void emu_compat32_dispatch(struct emu_compat32_thread* t, uint32_t nr, uint32_t guest_esp, uint64_t* saved_guest_esp,
	uint32_t guest_ebp) __attribute__((visibility("hidden")));

// The gate page, below 4 GiB, read-only and executable:
//   0   call gate (64-bit code): movabs $emu_compat32_call_entry, %r11; jmp *%r11
//   16  exit gate (64-bit code): movabs $emu_compat32_exit_entry, %r11; jmp *%r11
//   32  the address of the call trampoline, which the stubs call through
//   48  sigreturn gate (64-bit code): movabs $emu_compat32_sigreturn_entry, %r11; jmp *%r11
//   64  the 32-bit trampolines (emu_compat32_gates32): call, enter, return and sigreturn
#define GATE_CALL      0
#define GATE_EXIT      16
#define GATE_CALL_PTR  32
#define GATE_SIGRETURN 48
#define GATE_CODE32    64
_Static_assert(GATE_CODE32 == EMU_COMPAT32_GATE_CODE64_SIZE, "the 64-bit gates come first");

static pthread_once_t g_init_once = PTHREAD_ONCE_INIT;
static uint32_t g_gate_page;
static uint32_t g_gate_size;
static uint32_t g_gate_return;
static uint32_t g_sigreturn_eip;
static uint16_t g_code64_sel;
static int g_block_entry = -1;
static pthread_key_t g_thread_key;
static size_t g_host_altstack_size;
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
	if (t->own_altstack) {
		// signals that still come take the thread's own stack: no guest code runs here any more
		stack_t cur;
		if (sigaltstack(NULL, &cur) == 0 && (uint64_t)(uintptr_t)cur.ss_sp == t->host_altstack_sp) {
			stack_t off = { .ss_flags = SS_DISABLE };
			sigaltstack(&off, NULL);
		}
	}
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

	// the host handlers run there, with the kernel's 64-bit frame (whose size the auxiliary vector gives)
	size_t min = (size_t)getauxval(AT_MINSIGSTKSZ);
	g_host_altstack_size = 64 * 1024 + (min > 4096 ? min : 4096) * 2;

	if (pthread_key_create(&g_thread_key, free_thread_block) != 0) {
		fprintf(stderr, "mldr: cannot create the key of the i386 thread blocks\n");
		abort();
	}

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	g_host_altstack_size = (g_host_altstack_size + page - 1) & ~(page - 1);
	uint8_t* gates = emu_guest32_host_mmap(NULL, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (gates == MAP_FAILED) {
		fprintf(stderr, "mldr: cannot map the i386 mode-switch gates below 4 GiB: %s\n", strerror(errno));
		abort();
	}
	memset(gates, 0xcc, page);
	const uint32_t base = (uint32_t)(uintptr_t)gates;
	write_abs_jump(gates + GATE_CALL, (const void*)emu_compat32_call_entry);
	write_abs_jump(gates + GATE_EXIT, (const void*)emu_compat32_exit_entry);
	write_abs_jump(gates + GATE_SIGRETURN, (const void*)emu_compat32_sigreturn_entry);
	const size_t code32_size = (size_t)(emu_compat32_gates32_end - emu_compat32_gates32);
	if (GATE_CODE32 + code32_size > page) {
		fprintf(stderr, "mldr: the i386 mode-switch trampolines do not fit a page\n");
		abort();
	}
	memcpy(gates + GATE_CODE32, emu_compat32_gates32, code32_size);
	const uint32_t code32 = base + GATE_CODE32;
	const uint32_t call32 = code32 + (uint32_t)(emu_compat32_gates32_call - emu_compat32_gates32);
	memcpy(gates + GATE_CALL_PTR, &call32, 4);
	emu_compat32_enter_eip = code32 + (uint32_t)(emu_compat32_gates32_enter - emu_compat32_gates32);
	g_gate_return = code32 + (uint32_t)(emu_compat32_gates32_return - emu_compat32_gates32);
	g_sigreturn_eip = code32 + (uint32_t)(emu_compat32_gates32_sigreturn - emu_compat32_gates32);
	if (mprotect(gates, page, PROT_READ | PROT_EXEC) != 0) {
		fprintf(stderr, "mldr: cannot make the i386 mode-switch gates executable: %s\n", strerror(errno));
		abort();
	}
	g_gate_size = (uint32_t)page;
	__atomic_store_n(&g_gate_page, base, __ATOMIC_RELEASE);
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

uint32_t emu_compat32_sigreturn_eip(void)
{
	pthread_once(&g_init_once, init_once);
	return g_sigreturn_eip;
}

uint32_t emu_compat32_gate_page(uint32_t* size)
{
	const uint32_t base = __atomic_load_n(&g_gate_page, __ATOMIC_ACQUIRE);
	*size = base ? g_gate_size : 0;
	return base;
}

struct emu_compat32_thread* emu_compat32_thread_block(void)
{
	return t_block;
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

// A thread starts with a copy of its creator's TLS descriptors and segment registers, so the %gs of a thread mldr or a
// host library created, entering guest code for the first time (a callback), selects the creator's TSD. Such a thread
// gets a TSD of its own, all zeros, in the same descriptor; libsystem_kernel replaces it for a thread it starts
// (darling_thread_create's thread_set_tsd_base callback, which runs after this).
static void give_private_tsd(struct emu_compat32_thread* t, void* page)
{
	uint16_t gs;
	__asm__ volatile("movw %%gs, %0" : "=r"(gs));
	const unsigned entry = gs >> 3;
	if (gs == 0)
		return;
	if ((gs & 7) != 3 || entry < 12 || entry > 14) {
		// not a TLS descriptor: no TSD at all, as before guest code set one
		__asm__ volatile("movl %0, %%gs" :: "r"(0));
		return;
	}
	struct user_desc* d = &t->desc; // reused: below 4 GiB, and the block's own descriptor is set after this
	memset(d, 0, sizeof(*d));
	d->entry_number = entry;
	d->base_addr = (unsigned)(uintptr_t)page;
	d->limit = 0xfffff;
	d->seg_32bit = 1;
	d->limit_in_pages = 1;
	d->useable = 1;
	if (set_thread_area_64(d) != 0) {
		__asm__ volatile("movl %0, %%gs" :: "r"(0));
		return;
	}
	__asm__ volatile("movl %0, %%gs" :: "r"((uint32_t)gs));
}

// The block of the calling thread, made the first time the thread enters guest code. A thread a guest thread
// created starts with its creator's TLS descriptors (the GDT TLS entries are copied at clone), so this goes by the C
// library's thread-local pointer and not by the descriptor. The mapping holds, from its start: a guard page, the stack
// of callbacks that run outside a guest call, the block, the private TSD page, another guard page and the alternate
// stack of the host's signal handlers.
static struct emu_compat32_thread* current_thread(void)
{
	if (t_block)
		return t_block;
	pthread_once(&g_init_once, init_once);

	const size_t page = (size_t)sysconf(_SC_PAGESIZE);
	const size_t block_size = (sizeof(struct emu_compat32_thread) + page - 1) & ~(page - 1);
	const size_t size = page + CALLBACK_STACK_SIZE + block_size + page + page + g_host_altstack_size;
	uint8_t* map = emu_guest32_host_mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
	if (map == MAP_FAILED) {
		fprintf(stderr, "mldr: cannot map an i386 thread block below 4 GiB: %s\n", strerror(errno));
		abort();
	}
	uint8_t* block_at = map + page + CALLBACK_STACK_SIZE;
	uint8_t* tsd_page = block_at + block_size;
	uint8_t* altstack = tsd_page + page + page;
	mprotect(map, page, PROT_NONE);
	mprotect(tsd_page + page, page, PROT_NONE);

	struct emu_compat32_thread* t = (struct emu_compat32_thread*)block_at;
	memset(t, 0, sizeof(*t));
	t->self = (uint64_t)(uintptr_t)t;
	t->check = ~t->self;
	t->callback_stack_top = (uint32_t)(uintptr_t)(map + page + CALLBACK_STACK_SIZE);
	write_far_pointer(t->call_fp, g_gate_page + GATE_CALL, g_code64_sel);
	write_far_pointer(t->exit_fp, g_gate_page + GATE_EXIT, g_code64_sel);
	write_far_pointer(t->sigreturn_fp, g_gate_page + GATE_SIGRETURN, g_code64_sel);
	t->guest_altstack.flags = EMU_GUEST_SS_DISABLE;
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

	give_private_tsd(t, tsd_page);

	memset(&t->desc, 0, sizeof(t->desc));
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

	// The host's handlers run on this stack when they interrupt guest code, whose stack is the guest's. A thread that
	// already has an alternate stack (a host library's) keeps it.
	stack_t cur;
	if (sigaltstack(NULL, &cur) == 0 && (cur.ss_flags & SS_DISABLE)) {
		stack_t ss = { .ss_sp = altstack, .ss_size = g_host_altstack_size, .ss_flags = 0 };
		if (sigaltstack(&ss, NULL) != 0) {
			fprintf(stderr, "mldr: cannot set the signal stack of an i386 thread: %s\n", strerror(errno));
			abort();
		}
		t->own_altstack = true;
		t->host_altstack_sp = (uint64_t)(uintptr_t)altstack;
		t->host_altstack_size = g_host_altstack_size;
	} else {
		t->host_altstack_sp = (uint64_t)(uintptr_t)cur.ss_sp;
		t->host_altstack_size = cur.ss_size;
	}

	t_block = t;
	pthread_setspecific(g_thread_key, t);
	emu_compat32_signals_thread_init(t);
	return t;
}

bool emu_compat32_guest_sigmask(uint64_t* mask)
{
	struct emu_compat32_thread* t = t_block;
	if (t == NULL)
		return false;
	uint64_t current = 0;
	syscall(SYS_rt_sigprocmask, SIG_BLOCK, NULL, &current, sizeof(current));
	*mask = current & ~__atomic_load_n(&t->held, __ATOMIC_RELAXED);
	return true;
}

void emu_compat32_adopt_guest_sigmask(sigset_t* mask)
{
	sigaddset(mask, 32);
	sigaddset(mask, 33);
}

void* emu_compat32_current_block(void)
{
	return t_block;
}

// Whether guest stack pointer `b` lies in the mapping that holds `a`.
static bool same_mapping(uint64_t a, uint64_t b)
{
	int fd = open("/proc/self/maps", O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return false;
	char buf[4096];
	size_t len = 0;
	bool same = false, done = false;
	while (!done) {
		ssize_t n = read(fd, buf + len, sizeof(buf) - 1 - len);
		if (n <= 0)
			break;
		len += (size_t)n;
		buf[len] = 0;
		char* line = buf;
		char* nl;
		while ((nl = strchr(line, '\n')) != NULL) {
			*nl = 0;
			unsigned long lo, hi;
			if (sscanf(line, "%lx-%lx", &lo, &hi) == 2 && a >= lo && a < hi) {
				same = b >= lo && b < hi;
				done = true;
				break;
			}
			line = nl + 1;
		}
		len = strlen(line);
		memmove(buf, line, len);
	}
	close(fd);
	return same;
}

// The guest left the callbacks from `left` inward (a longjmp out of them, libpng's and libjpeg's error handling) and
// now makes another call into mldr: the host frames of their calls are dead. The thread's state goes back to what it
// was when the guest made the call `left` runs in, and this call returns to the guest as that one would have.
static void leave_callbacks(struct emu_compat32_thread* t, const struct emu_compat32_callback* left,
	uint64_t* saved_guest_esp)
{
	if (!left->in_call) {
		fprintf(stderr, "mldr: a guest callback with no guest caller was left without returning\n");
		abort();
	}
	t->host_rsp = left->host_rsp;
	*saved_guest_esp = left->call_guest_esp;
	t->calls = left->call_outer;
	t->callbacks = (struct emu_compat32_callback*)left->frame.outer;
}

void emu_compat32_dispatch(struct emu_compat32_thread* t, uint32_t nr, uint32_t guest_esp, uint64_t* saved_guest_esp,
	uint32_t guest_ebp)
{
	if (t->callbacks && guest_esp >= t->callbacks->frame.caller_rsp) {
		const struct emu_callback_frame* left = emu_left_callback(&t->callbacks->frame, guest_esp,
			&t->guest_altstack, same_mapping);
		if (left)
			leave_callbacks(t, (const struct emu_compat32_callback*)left, saved_guest_esp);
	}
	struct emu_compat32_call call = {
		.saved_guest_esp = saved_guest_esp, .outer = t->calls, .guest_esp = guest_esp, .guest_ebp = guest_ebp,
	};
	t->calls = &call;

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
	t->calls = call.outer;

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
	const uint32_t guest_esp = t->guest_esp;
	const uint32_t base = guest_esp ? guest_esp : t->callback_stack_top;
	uint32_t sp = (uint32_t)((base - 64 - 4 * nargs) & ~15u);
	for (size_t i = 0; i < nargs; i++)
		((uint32_t*)(uintptr_t)sp)[i] = args[i];

	// The callback's frame pointer chain goes on into the guest code that made the call into mldr it runs in: ebp
	// points at a frame record above the arguments that holds the guest's ebp at that call and the return address
	// of the function that made it (the guest stub that called the call trampoline does not set up a frame). A
	// debugger or backtrace() then walks from the callback through the exit gate's return address to the guest's
	// caller. A callback with no guest call to return to starts a new chain (ebp 0), as a thread does.
	struct emu_compat32_call* const calls = t->calls;
	uint32_t ebp = 0;
	if (calls) {
		uint32_t* const record = (uint32_t*)(uintptr_t)(sp + 4 * nargs);
		record[0] = calls->guest_ebp;
		record[1] = *(const uint32_t*)(uintptr_t)(calls->guest_esp + 12);
		ebp = (uint32_t)(uintptr_t)record;
	}

	sp -= 4;
	*(uint32_t*)(uintptr_t)sp = g_gate_return;

	// What the guest's next call into mldr checks to see whether the guest left this callback (leave_callbacks).
	// Returning leaves exactly sp + 4; the callback's frames lie below sp.
	struct emu_compat32_callback cb = {
		.frame = { .caller_rsp = sp + 4, .outer = t->callbacks ? &t->callbacks->frame : NULL },
		.in_call = calls != NULL,
		.host_rsp = t->host_rsp,
		.call_guest_esp = calls ? (uint32_t)*calls->saved_guest_esp : 0,
		.call_outer = calls ? calls->outer : NULL,
	};
	struct emu_compat32_callback* const outer = t->callbacks;
	t->callbacks = &cb;

	struct emu_compat32_regs regs;
	memset(&regs, 0, sizeof(regs));
	regs.eip = fn;
	regs.esp = sp;
	regs.ebp = ebp;
	regs.eflags = 0x202;
	emu_compat32_enter(t, &regs);

	// as it was, also when a callback nested in this one was left (the exit gate skipped its frames)
	t->callbacks = outer;
	t->calls = calls;
	t->guest_esp = guest_esp;
	return regs.eax;
}

int emu_compat32_run(const struct emu_compat32_regs* in, emu_syscall32_cb_t syscall_cb)
{
	struct emu_compat32_thread* t = current_thread();
	if (!t->keeps_internal_blocked) {
		uint64_t internal = LIBC_INTERNAL_SIGNALS;
		syscall(SYS_rt_sigprocmask, SIG_BLOCK, &internal, NULL, sizeof(internal));
		t->keeps_internal_blocked = true;
	}
	struct emu_compat32_regs regs = *in;
	t->syscall_cb = syscall_cb;
	t->unwind_armed = true;
	const uint64_t host_rsp = t->host_rsp;
	if (setjmp(t->unwind) != 0) {
		// abandoned: the host frames of the guest's calls are gone
		t->unwind_armed = false;
		t->guest_esp = 0;
		t->host_rsp = host_rsp;
		t->calls = NULL;
		t->callbacks = NULL;
		return 0;
	}
	emu_compat32_enter(t, &regs);
	// the guest's entry function returned to nowhere it was given; nothing to go back to
	fprintf(stderr, "mldr: an i386 thread returned from its entry point\n");
	abort();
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

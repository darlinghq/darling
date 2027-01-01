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

// The signals of PowerPC guests. The guest's actions, blocked set and alternate stack are kept by the signal layer
// the i386 and x86_64 guests share (emu_syscall.c), which also decides what a signal does and, for the ones that
// arrive by the host's signals, holds them until the guest can take them. What is PowerPC's is how a handler is run:
// - mldr's handler for a host signal (the preempt hook) only has the backend call the interrupt callback soon, at the
//   next block boundary of the thread, and the signal waits as one that arrives in a system call does.
// - The interrupt callback and the return of a system call take the waiting signals (emu_guest_syscall_finish) and
//   build the signal frame of each on the guest's stack: the i386 Linux frame the guest's libsystem_kernel expects
//   (the siginfo and the flags, stack and mask of the context in the i386 Linux layout, little-endian), with the
//   machine context in the guest's byte order, as Mac OS X's ppc_exception_state, ppc_thread_state, ppc_float_state
//   and ppc_vector_state (<mach/ppc/_structs.h>). The thread then resumes in the handler, with the signal number,
//   the siginfo and the context in r3 to r5 and the sigreturn trampoline as the return address, as Mac OS X runs a
//   handler.
// - The handler returns through that trampoline, whose rt_sigreturn (i386 number 173, like the system calls of
//   emu_syscall32.c) reads the context back from the frame, so that what the handler changed in it applies.
// - A fault of the guest's own code (an access of memory that is not there, an illegal instruction) is delivered the
//   same way at once, without a host signal. With no handler for it, or with it blocked, the process ends with it.

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif

#include "emu_ppc.h"
#include "emu_ppc_backend.h"
#include "../emu_abi32.h"
#include "../emu_bridge.h"
#include "../emu_callback_frames.h"
#include "../emu_syscall_shared.h"
#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// The frame, from the stack pointer the handler starts with: the linkage area of a PowerPC frame (the back chain, then
// the words of the caller's linkage that a function saves its LR in), the siginfo and the ucontext
#define FRAME_LINKAGE 64
#define FRAME_INFO FRAME_LINKAGE
#define FRAME_INFO_SIZE 128
#define FRAME_UCONTEXT (FRAME_INFO + FRAME_INFO_SIZE)
// A function that calls none uses up to 224 bytes below its stack pointer without a frame, which a signal must leave
#define RED_ZONE 224

// The ucontext of the i386 Linux layout with Mac OS X's machine context (xnu's sigaction.h, struct linux_ucontext in
// the ppc build): the integers of the context itself, its stack and mask are little-endian, the machine context is the
// guest's.
#define UC_FLAGS 0
#define UC_LINK 4
#define UC_STACK 8
#define UC_STACK_SP (UC_STACK + 0)
#define UC_STACK_FLAGS (UC_STACK + 4)
#define UC_STACK_SIZE (UC_STACK + 8)
#define UC_MCONTEXT 20
// struct ppc_exception_state: dar, dsisr, exception, then 20 bytes of padding
#define MC_ES UC_MCONTEXT
#define MC_ES_SIZE 32
// struct ppc_thread_state: srr0, srr1, r0-r31, cr, xer, lr, ctr, mq, vrsave
#define MC_SS (MC_ES + MC_ES_SIZE)
#define MC_SS_SIZE 160
#define SS_SRR0 0
#define SS_SRR1 4
#define SS_GPR 8
#define SS_CR (SS_GPR + 32 * 4)
#define SS_XER (SS_CR + 4)
#define SS_LR (SS_XER + 4)
#define SS_CTR (SS_LR + 4)
#define SS_MQ (SS_CTR + 4)
#define SS_VRSAVE (SS_MQ + 4)
// struct ppc_float_state: f0-f31, then the FPSCR in a double word whose low word it is
#define MC_FS (MC_SS + MC_SS_SIZE)
#define MC_FS_SIZE (32 * 8 + 8)
#define FS_FPSCR (32 * 8 + 4)
// struct ppc_vector_state: v0-v31, the VSCR in the last word of a vector, 16 bytes of padding, the word that says which
// registers are valid, then 28 bytes of padding
#define MC_VS (MC_FS + MC_FS_SIZE)
#define MC_VS_SIZE (144 * 4)
#define VS_VSCR (32 * 16)
#define VS_VRVALID (VS_VSCR + 16 + 16)
// uc_flags: the interrupted code has used AltiVec, so the vector state is its registers, and rt_sigreturn loads them
// (LINUX_PPC_UC_VECTORS of xnu's sigaction.h, which tells the handler by the size of its machine context)
#define UC_FLAG_VECTORS 1
#define UC_SIGMASK (MC_VS + MC_VS_SIZE)
#define UC_SIZE (UC_SIGMASK + 8)

#define FRAME_SIZE ((FRAME_UCONTEXT + UC_SIZE + 15) & ~15)

_Static_assert(sizeof(struct i386_siginfo) == FRAME_INFO_SIZE, "the siginfo of the frame");
_Static_assert(UC_SIZE == 1060, "struct linux_ucontext of the ppc build");

// The MSR a program in user mode has: external interrupts, user mode, floating-point available, machine check,
// instruction and data translation, recoverable interrupt
#define USER_MSR 0xf032
#define STACK_ALIGN 16
// The words of the vector registers of a thread that has not used AltiVec (a NaN), and its VSCR (non-Java mode)
#define UNUSED_VECTOR_WORD 0x7fffdeadU
#define INITIAL_VSCR 0x00010000U

static emu_ppc_interrupt_fn g_interrupt;
static __thread struct emu_ppc_cpu* t_cpu;
// The registers of the code each running handler of this thread interrupted (the frames of the handlers are built on the stack, in
// the guest's byte order, and the dump of DARLING_PPC_TRACE=pcdump reads these instead)
#define MAX_INTERRUPTED 8
static __thread struct emu_ppc_cpu t_interrupted[MAX_INTERRUPTED];
static __thread unsigned int t_interrupted_count;

static void put_be32(uint8_t* p, uint32_t v)
{
	v = __builtin_bswap32(v);
	memcpy(p, &v, 4);
}

static uint32_t get_be32(const uint8_t* p)
{
	uint32_t v;
	memcpy(&v, p, 4);
	return __builtin_bswap32(v);
}

static void put_be64(uint8_t* p, uint64_t v)
{
	v = __builtin_bswap64(v);
	memcpy(p, &v, 8);
}

static uint64_t get_be64(const uint8_t* p)
{
	uint64_t v;
	memcpy(&v, p, 8);
	return __builtin_bswap64(v);
}

static void put_le32(uint8_t* p, uint32_t v)
{
	memcpy(p, &v, 4);
}

static uint32_t get_le32(const uint8_t* p)
{
	uint32_t v;
	memcpy(&v, p, 4);
	return v;
}

// The context of the interrupted code: the registers of cpu, `fault` for the exception state (or NULL)
static void save_context(uint8_t* uc, const struct emu_ppc_cpu* cpu, const struct emu_ppc_fault* fault,
	const struct emu_signal_request* req)
{
	memset(uc, 0, UC_SIZE);
	put_le32(uc + UC_STACK_SP, (uint32_t)req->altstack.sp);
	put_le32(uc + UC_STACK_FLAGS, (uint32_t)req->altstack.flags);
	put_le32(uc + UC_STACK_SIZE, (uint32_t)req->altstack.size);
	if (fault != NULL) {
		put_be32(uc + MC_ES + 0, fault->dar);
		put_be32(uc + MC_ES + 4, fault->dsisr);
		put_be32(uc + MC_ES + 8, fault->exception);
	}
	uint8_t* ss = uc + MC_SS;
	put_be32(ss + SS_SRR0, cpu->pc);
	put_be32(ss + SS_SRR1, USER_MSR);
	for (int i = 0; i < 32; i++)
		put_be32(ss + SS_GPR + 4 * i, cpu->gpr[i]);
	put_be32(ss + SS_CR, cpu->cr);
	put_be32(ss + SS_XER, cpu->xer);
	put_be32(ss + SS_LR, cpu->lr);
	put_be32(ss + SS_CTR, cpu->ctr);
	put_be32(ss + SS_VRSAVE, cpu->vrsave);
	uint8_t* fs = uc + MC_FS;
	for (int i = 0; i < 32; i++)
		put_be64(fs + 8 * i, cpu->fpr[i]);
	put_be32(fs + FS_FPSCR, cpu->fpscr);
	uint8_t* vs = uc + MC_VS;
	if (cpu->vector_valid) {
		put_le32(uc + UC_FLAGS, UC_FLAG_VECTORS);
		memcpy(vs, cpu->vr, sizeof(cpu->vr));
		put_be32(vs + VS_VSCR + 12, cpu->vscr);
		put_be32(vs + VS_VRVALID, 0xffffffffU);
	} else {
		// what thread_get_state() gives for a thread that has not used AltiVec
		for (int i = 0; i < 32 * 4; i++)
			put_be32(vs + 4 * i, UNUSED_VECTOR_WORD);
		put_be32(vs + VS_VSCR + 12, INITIAL_VSCR);
	}
	memcpy(uc + UC_SIGMASK, &req->old_mask, 8);
}

int emu_ppc_signals_deliver(struct emu_ppc_cpu* cpu, const struct emu_signal_request* req,
	const struct emu_ppc_fault* fault)
{
	uint32_t sp = cpu->gpr[1];
	// on the alternate stack, if the handler asks for it and the code is not on it already
	if ((req->action.flags & EMU_GUEST_SA_ONSTACK) && !(req->altstack.flags & EMU_GUEST_SS_DISABLE) &&
		req->altstack.size != 0 && !emu_on_guest_stack(&req->altstack, sp))
		sp = (uint32_t)(req->altstack.sp + req->altstack.size);
	else
		sp -= RED_ZONE;
	const uint32_t frame = (sp - FRAME_SIZE) & ~(uint32_t)(STACK_ALIGN - 1);
	if (frame >= sp)
		return false;

	uint8_t buf[FRAME_SIZE];
	memset(buf, 0, sizeof(buf));
	put_be32(buf, cpu->gpr[1]); // the back chain
	struct i386_siginfo info;
	emu_siginfo_host_to_i386((const siginfo_t*)req->info, &info);
	memcpy(buf + FRAME_INFO, &info, sizeof(info));
	save_context(buf + FRAME_UCONTEXT, cpu, fault, req);
	if (emu_copy_to_guest((void*)(uintptr_t)frame, buf, sizeof(buf)) != 0)
		return false;

	if (t_interrupted_count < MAX_INTERRUPTED)
		t_interrupted[t_interrupted_count] = *cpu;
	t_interrupted_count++;
	const uint32_t restorer = (uint32_t)req->action.restorer;
	cpu->gpr[1] = frame;
	cpu->gpr[3] = (uint32_t)req->sig;
	cpu->gpr[4] = frame + FRAME_INFO;
	cpu->gpr[5] = frame + FRAME_UCONTEXT;
	// a function called through a pointer may take its own address from r12
	cpu->gpr[12] = (uint32_t)req->action.handler;
	cpu->lr = restorer;
	cpu->pc = (uint32_t)req->action.handler;
	return true;
}

// The outermost frame is built first, the ones on top of it run first
static int deliver_chain(struct emu_ppc_cpu* cpu, const struct emu_signal_request* req)
{
	for (; req != NULL; req = req->nested)
		if (!emu_ppc_signals_deliver(cpu, req, NULL))
			return false;
	return true;
}

int emu_ppc_signals_syscall_return(struct emu_ppc_cpu* cpu, const struct emu_signal_request* req, long ret,
	bool frame_restored)
{
	// After rt_sigreturn the registers are those of the context that the returning handler interrupted, and the next
	// handler interrupts that context in turn: they stay as they are. Otherwise a call that is to be made again after
	// the handler leaves its registers as they were, and the program counter at the sc; any other gives the handler's
	// context its result.
	if (!frame_restored) {
		if (req->restart_syscall)
			cpu->pc -= 4;
		else
			cpu->gpr[3] = (uint32_t)ret;
	}
	return deliver_chain(cpu, req);
}

int emu_ppc_signals_poll(struct emu_ppc_cpu* cpu)
{
	const struct emu_signal_request* req = NULL;
	emu_guest_syscall_finish(0, 0, 0, &req);
	return req == NULL || deliver_chain(cpu, req);
}

int emu_ppc_signals_fault(struct emu_ppc_cpu* cpu, const struct emu_ppc_fault* fault)
{
	siginfo_t info;
	memset(&info, 0, sizeof(info));
	info.si_signo = fault->sig;
	info.si_code = fault->code;
	info.si_addr = (void*)(uintptr_t)fault->addr;
	const struct emu_signal_request* req = NULL;
	if (!emu_guest_fault_request(fault->sig, &info, &req))
		return false;
	return emu_ppc_signals_deliver(cpu, req, fault);
}

// The hook of rt_sigreturn: the context of the frame that the handler returned through, which r1 points at, becomes the
// guest's. The mask the frame holds is the one the guest had before the handler.
static int ppc_sigreturn(uint64_t* guest_mask)
{
	struct emu_ppc_cpu* cpu = t_cpu;
	if (cpu == NULL || (cpu->gpr[1] & (STACK_ALIGN - 1)) != 0)
		return -EFAULT;
	uint8_t uc[UC_SIZE];
	if (emu_copy_from_guest(uc, (const void*)(uintptr_t)(cpu->gpr[1] + FRAME_UCONTEXT), sizeof(uc)) != 0)
		return -EFAULT;

	const uint8_t* ss = uc + MC_SS;
	cpu->pc = get_be32(ss + SS_SRR0);
	for (int i = 0; i < 32; i++)
		cpu->gpr[i] = get_be32(ss + SS_GPR + 4 * i);
	cpu->cr = get_be32(ss + SS_CR);
	cpu->xer = get_be32(ss + SS_XER);
	cpu->lr = get_be32(ss + SS_LR);
	cpu->ctr = get_be32(ss + SS_CTR);
	cpu->vrsave = get_be32(ss + SS_VRSAVE);
	const uint8_t* fs = uc + MC_FS;
	for (int i = 0; i < 32; i++)
		cpu->fpr[i] = get_be64(fs + 8 * i);
	cpu->fpscr = get_be32(fs + FS_FPSCR);
	const uint8_t* vs = uc + MC_VS;
	// a G3 has no vector registers, whatever thread_set_state() was asked to put there
	cpu->vector_valid = (get_le32(uc + UC_FLAGS) & UC_FLAG_VECTORS) != 0 && emu_ppc_model() == EMU_PPC_MODEL_G4;
	if (cpu->vector_valid) {
		memcpy(cpu->vr, vs, sizeof(cpu->vr));
		cpu->vscr = get_be32(vs + VS_VSCR + 12);
	}

	// the alternate stack of the frame, which the handler left as it wanted it (the signal layer takes it back from
	// the context, as Linux's sigreturn does); a failure leaves the one the thread has
	struct emu_guest_stack stack = {
		.sp = get_le32(uc + UC_STACK_SP),
		.flags = (int32_t)get_le32(uc + UC_STACK_FLAGS),
		.size = get_le32(uc + UC_STACK_SIZE),
	};
	if (stack.flags == EMU_GUEST_SS_ONSTACK)
		stack.flags = 0;
	emu_guest_sigaltstack_struct(&stack, NULL, 0);

	if (t_interrupted_count > 0)
		t_interrupted_count--;
	memcpy(guest_mask, uc + UC_SIGMASK, sizeof(*guest_mask));
	return 1;
}

// A host signal arrived on a thread: if guest code runs on it, the guest takes the signal at its next safe point
// (the signal waits as one that arrives in a system call does). A fault that the kernel raised (si_code above 0) is
// mldr's own: the backend takes the faults of the guest's accesses before the host signal layer sees them, and one that
// comes here cannot be put off, as the instruction would fault again.
static int ppc_preempt(int* sig, void* info, void* ucontext, uint64_t* guest_mask)
{
	(void)ucontext;
	(void)guest_mask;
	const siginfo_t* si = info;
	const bool fault_signal = *sig == SIGSEGV || *sig == SIGBUS || *sig == SIGILL || *sig == SIGFPE || *sig == SIGTRAP;
	if (!emu_ppc_thread_runs_guest() || (fault_signal && si->si_code > 0))
		return EMU_SIGNAL_NO_GUEST_THREAD;
	g_interrupt();
	return EMU_SIGNAL_AT_SYSCALL_RETURN;
}

static int ppc_deliver(int sig, const void* info, void* ucontext, const struct emu_guest_sigaction* action,
	const struct emu_guest_stack* altstack, uint64_t old_mask)
{
	// the guest's registers are not in the host's context: never delivered from the host's handler
	(void)sig;
	(void)info;
	(void)ucontext;
	(void)action;
	(void)altstack;
	(void)old_mask;
	return EMU_SIGNAL_NO_GUEST_THREAD;
}

void emu_ppc_signals_interrupted(struct emu_ppc_cpu* out, unsigned int max, unsigned int* count)
{
	unsigned int n = t_interrupted_count < MAX_INTERRUPTED ? t_interrupted_count : MAX_INTERRUPTED;
	if (n > max)
		n = max;
	memcpy(out, t_interrupted, n * sizeof(*out));
	*count = n;
}

void emu_ppc_signals_set_current(struct emu_ppc_cpu* cpu)
{
	t_cpu = cpu;
}

struct emu_ppc_cpu* emu_ppc_signals_current(void)
{
	return t_cpu;
}

void emu_ppc_signals_init(void (*interrupt)(void), uint32_t restorer)
{
	g_interrupt = interrupt;
	emu_guest_set_default_restorer32(restorer);
	emu_signals_set_hooks(ppc_preempt, ppc_deliver, ppc_sigreturn);
}

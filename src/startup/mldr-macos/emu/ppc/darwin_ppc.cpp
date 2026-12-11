/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Derived from Darling's src/startup/mldr/emu/ppc/backend/darling_ppc.cpp (Copyright (C) 2026 Lubos
 * Dolezel, GPL-3.0-or-later). It is a copy because Darling's backend hardcodes the guest base to 0
 * (the process's low 4 GiB), which arm64 macOS cannot give a process (__PAGEZERO is 4 GiB). Changes:
 * the guest's 4 GiB window sits at a host base address passed by the caller; the interrupt,
 * invalidate and protect entry points are left out (nothing here needs them yet); the SI_KERNEL
 * check in the fault handler is dropped on purpose: Darwin has no such si_code and
 * `info->si_code > 0` already excludes signals sent with kill or raise there. Engine's own test
 * failures on macOS: Linux-only tests (/proc/self/maps in TestSignalStack, /proc/self/statm) and one
 * HostFault g_fault_on_altstack failure, not investigated. */

#include "emu_ppc_backend.h"

#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>

#include "Core/PowerPC/CPUContext.h"
#include "Core/PowerPC/CodeInvalidation.h"
#include "Core/PowerPC/CodeProtection.h"
#include "Core/PowerPC/CoreType.h"
#include "Core/PowerPC/Gekko.h"
#include "Core/PowerPC/Host.h"
#include "Core/PowerPC/HostFault.h"
#include "Core/PowerPC/Interpreter/ExceptionUtils.h"
#include "Core/PowerPC/PowerPC.h"

namespace
{
void ToCpu(const PowerPC::PowerPCState& state, u32 pc, emu_ppc_cpu* cpu)
{
	for (int i = 0; i < 32; i++)
	{
		cpu->gpr[i] = state.gpr[i];
		cpu->fpr[i] = state.ps[i].PS0AsU64();
	}
	cpu->pc = pc;
	cpu->lr = state.spr[SPR_LR];
	cpu->ctr = state.spr[SPR_CTR];
	cpu->cr = state.cr.Get();
	cpu->xer = state.GetXER().Hex;
	cpu->fpscr = state.fpscr.Hex;
	cpu->vrsave = state.spr[256];
	cpu->tsd_base = state.spr[SPR_SPRG3];
}

// Returns where execution goes on.
u32 FromCpu(const emu_ppc_cpu& cpu, PowerPC::PowerPCState* state)
{
	for (int i = 0; i < 32; i++)
	{
		state->gpr[i] = cpu.gpr[i];
		state->ps[i].SetPS0(cpu.fpr[i]);
	}
	state->spr[SPR_LR] = cpu.lr;
	state->spr[SPR_CTR] = cpu.ctr;
	state->cr.Set(cpu.cr);
	state->SetXER(UReg_XER{cpu.xer});
	if (state->fpscr.Hex != cpu.fpscr)
	{
		state->fpscr.Hex = cpu.fpscr;
		PowerPC::RoundingModeUpdated(*state);
	}
	state->spr[256] = cpu.vrsave;
	state->spr[SPR_SPRG3] = cpu.tsd_base;
	return cpu.pc;
}

class DarlingHost final : public PowerPC::Host
{
public:
	DarlingHost(emu_ppc_cpu* cpu, const emu_ppc_host_ops* ops, PowerPC::CPUContext* ctx)
		: m_cpu(cpu), m_ops(ops), m_ctx(ctx) {}

	void SystemCall(PowerPC::PowerPCState& state, u32 inst) override
	{
		ToCpu(state, state.npc, m_cpu);
		const emu_ppc_next next = m_ops->system_call(m_cpu, inst);
		state.npc = FromCpu(*m_cpu, &state);
		// A system call ends the reservation, as an interrupt does.
		state.reserve = false;
		if (next == EMU_PPC_STOP)
			m_ctx->Stop();
	}

	void Exception(PowerPC::PowerPCState& state) override
	{
		emu_ppc_exception kind;
		u32 cause = 0;
		u32 address = 0;
		if (state.Exceptions & EXCEPTION_PROGRAM)
		{
			kind = EMU_PPC_EXCEPTION_PROGRAM;
			cause = state.spr[SPR_SRR1];
		}
		else if (state.Exceptions & EXCEPTION_ALIGNMENT)
		{
			kind = EMU_PPC_EXCEPTION_ALIGNMENT;
			address = state.spr[SPR_DAR];
		}
		else if (state.Exceptions & EXCEPTION_ISI)
		{
			// an instruction fetch from memory that is not there: the address is the instruction's
			kind = EMU_PPC_EXCEPTION_DATA;
			address = state.pc;
		}
		else
		{
			kind = EMU_PPC_EXCEPTION_DATA;
			address = state.spr[SPR_DAR];
		}
		state.Exceptions = 0;
		state.reserve = false;

		ToCpu(state, state.pc, m_cpu);
		const emu_ppc_next next = m_ops->exception(m_cpu, kind, cause, address);
		state.npc = FromCpu(*m_cpu, &state);
		if (next == EMU_PPC_STOP)
			m_ctx->Stop();
	}

	void Interrupt(PowerPC::PowerPCState& state) override
	{
		ToCpu(state, state.pc, m_cpu);
		const emu_ppc_next next = m_ops->interrupt(m_cpu);
		state.npc = FromCpu(*m_cpu, &state);
		state.reserve = false;
		if (next == EMU_PPC_STOP)
			m_ctx->Stop();
	}

	u64 TimeBase() override { return m_ops->time_base(); }

private:
	emu_ppc_cpu* m_cpu;
	const emu_ppc_host_ops* m_ops;
	PowerPC::CPUContext* m_ctx;
};

// The context of the calling thread, made by its first run and destroyed with the thread. The guest's memory is the
// 4 GiB window at g_base. SelectCore aborts on a DARLING_PPC_CORE that names no core.
thread_local std::unique_ptr<PowerPC::CPUContext> t_context;
uintptr_t g_base = 0;

PowerPC::CPUContext& ThisThreadContext()
{
	if (!t_context)
	{
		t_context = std::make_unique<PowerPC::CPUContext>(g_base, PowerPC::SelectCore());
	}
	return *t_context;
}

struct sigaction g_previous_segv;
struct sigaction g_previous_bus;

// A guest load, store or fetch of memory that is not mapped (or not with that access) faults on the host. The core
// turns it into the guest's DSI or ISI exception, which reaches mldr as EMU_PPC_EXCEPTION_DATA. HandleHostFault does
// not return for the interpreter's faults; for a JIT's it returns true once the context resumes the thread, and
// nothing is chained then. Any other fault is mldr's own, and goes to the handler that was there before.
void HostFaultHandler(int sig, siginfo_t* info, void* context)
{
	// Only a fault the kernel raised for an access is the guest's: a signal that a process sent (kill, raise,
	// pthread_kill; si_code 0 or negative) has no address, and its sender's pid would read as one.
	if (info->si_code > 0 && PowerPC::HandleHostFault(info->si_addr, context))
		return;
	const struct sigaction& previous = sig == SIGBUS ? g_previous_bus : g_previous_segv;
	if (previous.sa_flags & SA_SIGINFO)
	{
		previous.sa_sigaction(sig, info, context);
	}
	else if (previous.sa_handler != SIG_DFL && previous.sa_handler != SIG_IGN)
	{
		previous.sa_handler(sig);
	}
	else
	{
		// the default action: the fault happens again when the handler returns
		signal(sig, SIG_DFL);
	}
}

void InstallHostFaultHandler()
{
	static std::once_flag once;
	std::call_once(once, [] {
		struct sigaction action = {};
		action.sa_sigaction = HostFaultHandler;
		// SA_NODEFER: HandleHostFault leaves the handler with a longjmp, which keeps the signal mask
		action.sa_flags = SA_SIGINFO | SA_NODEFER | SA_ONSTACK;
		sigemptyset(&action.sa_mask);
		sigaction(SIGSEGV, &action, &g_previous_segv);
		sigaction(SIGBUS, &action, &g_previous_bus);
	});
}
}  // namespace

extern "C" __attribute__((visibility("default"))) void darwin_ppc_run(uintptr_t base, emu_ppc_cpu* cpu,
	const emu_ppc_host_ops* ops)
{
	if (t_context && g_base != base)
		abort();
	g_base = base;
	// Dolphin interprets a block's first N runs before translating it (default 3), so a guest that runs
	// each block once never executes JIT code. DARWIN_PPC_INTERPRETED_HITS overrides it (tests use 0).
	if (const char* hits = getenv("DARWIN_PPC_INTERPRETED_HITS"))
	{
		char* end = nullptr;
		errno = 0;
		const unsigned long value = strtoul(hits, &end, 10);
		if (*hits == '\0' || *end != '\0' || errno != 0 || value > UINT32_MAX ||
			!PowerPC::CPUContext::SetDefaultInterpretedHits(static_cast<u32>(value)))
		{
			fprintf(stderr, "ppc_host: DARWIN_PPC_INTERPRETED_HITS=\"%s\" is not a valid hit count\n", hits);
			exit(70);
		}
	}
	PowerPC::CPUContext& ctx = ThisThreadContext();
	PowerPC::PowerPCState& state = ctx.GetPPCState();
	state.pc = FromCpu(*cpu, &state);

	DarlingHost host(cpu, ops, &ctx);
	InstallHostFaultHandler();
	ctx.Run(host);
}

// Blocks this thread's core has translated; 0 on the interpreter or before the first run.
extern "C" __attribute__((visibility("default"))) size_t darwin_ppc_block_count(void)
{
	return t_context ? t_context->GetBlockCount() : 0;
}

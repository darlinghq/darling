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

// libdarling-ppc.so: the PowerPC CPU backend of mldr (emu/ppc/emu_ppc_backend.h), Dolphin's PowerPC cores
// (src/external/dolphin-ppc) behind a C interface. Each host thread that runs guest code has one CPUContext, which
// DARLING_PPC_CORE chooses the core of (interpreter, cached or jit).

#include "../emu_ppc_backend.h"

#include <algorithm>
#include <csignal>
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

// The context of the calling thread, made by its first run and destroyed with the thread. The guest's memory is this
// process's low 4 GiB. SelectCore aborts on a DARLING_PPC_CORE that names no core.
thread_local std::unique_ptr<PowerPC::CPUContext> t_context;
// The interpreter of the context above, for darling_ppc_interrupt, which a signal handler calls: the library is
// dlopen'ed and the default TLS model could call malloc, so this one is initial-exec.
__attribute__((tls_model("initial-exec"))) thread_local Interpreter* t_interrupt_target = nullptr;

PowerPC::CPUContext& ThisThreadContext()
{
	if (!t_context)
	{
		t_context = std::make_unique<PowerPC::CPUContext>(uintptr_t{0}, PowerPC::SelectCore());
		t_interrupt_target = &t_context->GetInterpreter();
	}
	return *t_context;
}

// The part of [start, start + length) that is guest memory, which is the low 4 GiB; false if there is none
bool GuestRange(uint64_t start, uint64_t length, u32* address, u32* clamped)
{
	if (length == 0 || start > UINT32_MAX)
		return false;
	*address = static_cast<u32>(start);
	*clamped = static_cast<u32>(std::min<uint64_t>(length, UINT32_MAX));
	return true;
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
	if (info->si_code > 0 && info->si_code != SI_KERNEL && PowerPC::HandleHostFault(info->si_addr, context))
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

extern "C" __attribute__((visibility("default"))) uint32_t darling_ppc_abi_version(void)
{
	return EMU_PPC_BACKEND_ABI_VERSION;
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_run(emu_ppc_cpu* cpu,
	const emu_ppc_host_ops* ops)
{
	PowerPC::CPUContext& ctx = ThisThreadContext();
	PowerPC::PowerPCState& state = ctx.GetPPCState();
	// A run nested in a callback of the outer one (mldr calling a guest function) shares the context: the outer run
	// reloads its registers from its own emu_ppc_cpu when the callback returns.
	state.pc = FromCpu(*cpu, &state);

	DarlingHost host(cpu, ops, &ctx);
	InstallHostFaultHandler();
	ctx.Run(host);
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_interrupt(void)
{
	Interpreter* const target = t_interrupt_target;
	if (target != nullptr)
		target->RequestInterrupt();
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_invalidate(uint64_t start, uint64_t length)
{
	u32 address, clamped;
	if (!GuestRange(start, length, &address, &clamped))
		return;
	if (t_context)
	{
		t_context->InvalidateCode(address, clamped);
		return;
	}
	// a thread that never ran guest code has no cache of its own to drop
	PowerPC::InvalidationQueue::QueueForAll(address, clamped);
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_protect(uint64_t start, uint64_t length, int prot)
{
	u32 address, clamped;
	if (GuestRange(start, length, &address, &clamped))
		PowerPC::ProtectCode(address, clamped, prot);
}

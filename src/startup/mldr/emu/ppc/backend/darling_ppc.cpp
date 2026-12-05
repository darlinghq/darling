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

// libdarling-ppc.so: the PowerPC CPU backend of mldr (emu/ppc/emu_ppc_backend.h), Dolphin's PowerPC interpreter
// (src/external/dolphin-ppc) behind a C interface.

#include "../emu_ppc_backend.h"

#include "Core/PowerPC/Gekko.h"
#include "Core/PowerPC/Host.h"
#include "Core/PowerPC/Interpreter/ExceptionUtils.h"
#include "Core/PowerPC/Interpreter/Interpreter.h"
#include "Core/PowerPC/MMU.h"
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
	DarlingHost(emu_ppc_cpu* cpu, const emu_ppc_host_ops* ops) : m_cpu(cpu), m_ops(ops) {}

	void SetInterpreter(Interpreter* interpreter) { m_interpreter = interpreter; }

	void SystemCall(PowerPC::PowerPCState& state, u32 inst) override
	{
		ToCpu(state, state.npc, m_cpu);
		const emu_ppc_next next = m_ops->system_call(m_cpu, inst);
		state.npc = FromCpu(*m_cpu, &state);
		// A system call ends the reservation, as an interrupt does.
		state.reserve = false;
		if (next == EMU_PPC_STOP)
			m_interpreter->Stop();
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
			m_interpreter->Stop();
	}

	u64 TimeBase() override { return m_ops->time_base(); }

private:
	emu_ppc_cpu* m_cpu;
	const emu_ppc_host_ops* m_ops;
	Interpreter* m_interpreter = nullptr;
};
}  // namespace

extern "C" __attribute__((visibility("default"))) uint32_t darling_ppc_abi_version(void)
{
	return EMU_PPC_BACKEND_ABI_VERSION;
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_run(emu_ppc_cpu* cpu,
	const emu_ppc_host_ops* ops)
{
	PowerPC::PowerPCState state;
	// user mode, with the floating-point unit available
	state.msr.PR = 1;
	state.msr.FP = 1;
	state.pc = FromCpu(*cpu, &state);
	state.fpscr.Hex = cpu->fpscr;

	// the guest's memory is this process's low 4 GiB
	PowerPC::MMU mmu(uintptr_t{0});
	DarlingHost host(cpu, ops);
	Interpreter interpreter(state, mmu, host);
	host.SetInterpreter(&interpreter);
	interpreter.Run();
}

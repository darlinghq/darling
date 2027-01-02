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

// The part of Darling's PowerPC CPU backend that does not depend on where the guest's 4 GiB window sits: the
// conversion between Dolphin's PowerPCState and emu_ppc_cpu, the PowerPC::Host that forwards system calls,
// exceptions and interrupts to mldr's emu_ppc_host_ops, and the host fault handler that hands guest memory faults to
// the core. darling_ppc.cpp (Linux, guest memory is the low 4 GiB) and the macOS host harness
// (src/startup/mldr-macos/emu/ppc/darwin_ppc.cpp, guest memory is a window at a chosen base) both include it.
// Everything is inline, so each including library carries its own copy and its own handler state.

#pragma once

#include "../emu_ppc_backend.h"

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "Core/PowerPC/CPUContext.h"
#include "Core/PowerPC/Gekko.h"
#include "Core/PowerPC/Host.h"
#include "Core/PowerPC/HostFault.h"
#include "Core/PowerPC/Interpreter/ExceptionUtils.h"
#include "Core/PowerPC/PowerPC.h"

// Where the guest's memory sits is the host's choice: the low 4 GiB, unless darling_ppc_set_guest_base (emu_ppc_backend.h) moved it to a window at
// a base of the host's.

namespace darling_ppc_backend
{
// The VSCR bits: non-Java mode (denormalized numbers are taken as zero), and saturation
constexpr u32 VSCR_NON_JAVA = 0x00010000;
constexpr u32 VSCR_SATURATION = 0x00000001;

// Between the byte order of the guest's memory and the emulator's, which is the reverse
inline void CopyVectorReversed(void* out, const void* in)
{
	u64 half[2];
	std::memcpy(half, in, sizeof(half));
	const u64 reversed[2] = {__builtin_bswap64(half[1]), __builtin_bswap64(half[0])};
	std::memcpy(out, reversed, sizeof(reversed));
}

inline void ToCpu(const PowerPC::PowerPCState& state, u32 pc, emu_ppc_cpu* cpu)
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
	if (state.vector_used)
	{
		for (int reg = 0; reg < 32; reg++)
			CopyVectorReversed(cpu->vr[reg], state.vr[reg].bytes);
		cpu->vscr = state.vscr;
		cpu->vector_valid = 1;
	}
	else
	{
		cpu->vector_valid = 0;
	}
}

// Returns where execution goes on.
inline u32 FromCpu(const emu_ppc_cpu& cpu, PowerPC::PowerPCState* state)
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
	if (cpu.vector_valid)
	{
		for (int reg = 0; reg < 32; reg++)
			CopyVectorReversed(state->vr[reg].bytes, cpu.vr[reg]);
		state->vscr = cpu.vscr & (VSCR_NON_JAVA | VSCR_SATURATION);
		state->vector_used = true;
	}
	else
	{
		// what a thread that has not used AltiVec starts with: non-Java mode
		state->vscr = VSCR_NON_JAVA;
		state->vector_used = false;
	}
	return cpu.pc;
}

// The native copy call (EMU_PPC_NATIVE_COPY_LEV in emu_ppc_backend.h). A piece is at most the distance of
// overlapping blocks, so that it never writes its own source: a fault part way leaves the source intact, and the
// guest can do the whole rest again.
inline u32 NativeCopy(uintptr_t base, u32 dst, u32 src, u32 length)
{
	constexpr u64 end_of_guest = u64{1} << 32;
	if (length == 0 || u64{dst} + length > end_of_guest || u64{src} + length > end_of_guest)
		return 0;
	// memmove's rule: forward unless the destination starts inside the source
	const bool forward = dst - src >= length;
	u32 piece = length < EMU_PPC_NATIVE_COPY_PIECE ? length : EMU_PPC_NATIVE_COPY_PIECE;
	const u32 shift = forward ? src - dst : dst - src;
	if (shift < length)
	{
		if (shift < EMU_PPC_NATIVE_COPY_MIN_SHIFT)
			return 0;
		piece = piece < shift ? piece : shift;
	}
	const u32 at = forward ? 0 : length - piece;
	uint8_t* const to = reinterpret_cast<uint8_t*>(base + (dst + at));
	const uint8_t* const from = reinterpret_cast<const uint8_t*>(base + (src + at));
	const bool done = PowerPC::Guarded(base, [to, from, piece] {
		// Every page is read and written before anything is copied, so that memory that is not there, or not writable,
		// leaves the destination as it was. The compare and swap writes the value it finds. The guard stays armed for
		// the copy: another thread may take the pages away in between.
		for (u32 i = 0; i < piece; i += 4096 - ((reinterpret_cast<uintptr_t>(from) + i) & 4095))
			static_cast<void>(*static_cast<const volatile uint8_t*>(from + i));
		for (u32 i = 0; i < piece; i += 4096 - ((reinterpret_cast<uintptr_t>(to) + i) & 4095))
		{
			uint8_t value = __atomic_load_n(to + i, __ATOMIC_RELAXED);
			__atomic_compare_exchange_n(to + i, &value, value, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED);
		}
		std::memcpy(to, from, piece);
	});
	return done ? piece : 0;
}

// The native compare call (EMU_PPC_NATIVE_COMPARE_LEV). It only reads, so unlike the copy it needs no probe of the
// pages: a fault anywhere leaves the whole piece to the guest, whose loop may stop before the missing page.
inline u32 NativeCompare(uintptr_t base, u32 a, u32 b, u32 length)
{
	constexpr u64 end_of_guest = u64{1} << 32;
	if (u64{a} + length > end_of_guest || u64{b} + length > end_of_guest)
		return EMU_PPC_NATIVE_COMPARE_NONE;
	const u32 piece = length < EMU_PPC_NATIVE_COPY_PIECE ? length : EMU_PPC_NATIVE_COPY_PIECE;
	const uint8_t* const pa = reinterpret_cast<const uint8_t*>(base + a);
	const uint8_t* const pb = reinterpret_cast<const uint8_t*>(base + b);
	u32 equal = 0;
	const bool done = PowerPC::Guarded(base, [pa, pb, piece, &equal] {
		for (u32 n; equal < piece; equal += n)
		{
			n = piece - equal < 256 ? piece - equal : 256;
			if (std::memcmp(pa + equal, pb + equal, n) != 0)
				break;
		}
		while (equal < piece && pa[equal] == pb[equal])
			equal++;
	});
	return done ? equal : EMU_PPC_NATIVE_COMPARE_NONE;
}

class DarlingHost final : public PowerPC::Host
{
public:
	// base: where the guest's 4 GiB are (the macOS host's window; 0 under Darling)
	DarlingHost(emu_ppc_cpu* cpu, const emu_ppc_host_ops* ops, PowerPC::CPUContext* ctx, uintptr_t base = 0)
		: m_cpu(cpu), m_ops(ops), m_ctx(ctx), m_base(base) {}

	void SystemCall(PowerPC::PowerPCState& state, u32 inst) override
	{
		// before the registers are copied out: short copies must stay cheap
		const u32 lev = (inst >> 5) & 0x7f;
		if (lev == EMU_PPC_NATIVE_COPY_LEV || lev == EMU_PPC_NATIVE_COMPARE_LEV)
		{
			const auto call = lev == EMU_PPC_NATIVE_COPY_LEV ? NativeCopy : NativeCompare;
			state.gpr[0] = call(m_base, state.gpr[3], state.gpr[4], state.gpr[5]);
			state.reserve = false;
			return;
		}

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
	uintptr_t m_base;
};

inline struct sigaction g_previous_segv;
inline struct sigaction g_previous_bus;

// A guest load, store or fetch of memory that is not mapped (or not with that access) faults on the host. The core
// turns it into the guest's DSI or ISI exception, which reaches mldr as EMU_PPC_EXCEPTION_DATA. HandleHostFault does
// not return for the interpreter's faults; for a JIT's it returns true once the context resumes the thread, and
// nothing is chained then. Any other fault is mldr's own, and goes to the handler that was there before.
inline void HostFaultHandler(int sig, siginfo_t* info, void* context)
{
	// Only a fault the kernel raised for an access is the guest's: a signal that a process sent (kill, raise,
	// pthread_kill; si_code 0 or negative) has no address, and its sender's pid would read as one.
	bool kernel_fault = info->si_code > 0;
#ifdef SI_KERNEL
	// Linux also reports some signals sent through the kernel with a positive code; they are not the guest's either
	kernel_fault = kernel_fault && info->si_code != SI_KERNEL;
#endif
	if (kernel_fault && PowerPC::HandleHostFault(info->si_addr, context))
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

inline void InstallHostFaultHandler()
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

// Dolphin interprets a start's first N entries before translating it (default 3), so a guest that enters each start
// once never executes JIT code. The environment variable `variable` overrides N (the jit tests set 0); `who` prefixes
// the message and exit(70) reports a value that is not a count.
inline void ApplyInterpretedHitsOverride(const char* variable, const char* who)
{
	const char* hits = getenv(variable);
	if (hits == nullptr)
		return;
	char* end = nullptr;
	errno = 0;
	const unsigned long value = strtoul(hits, &end, 10);
	if (*hits == '\0' || *end != '\0' || errno != 0 || value > UINT32_MAX ||
		!PowerPC::CPUContext::SetDefaultInterpretedHits(static_cast<u32>(value)))
	{
		fprintf(stderr, "%s: %s=\"%s\" is not a valid hit count\n", who, variable, hits);
		exit(70);
	}
}
}  // namespace darling_ppc_backend

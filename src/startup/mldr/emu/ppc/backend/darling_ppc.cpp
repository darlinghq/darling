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

#include "darling_ppc_common.h"

#include <algorithm>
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
using namespace darling_ppc_backend;

// The context of the calling thread, made by its first run and destroyed with the thread. The guest's memory is this
// process's low 4 GiB. SelectCore aborts on a DARLING_PPC_CORE that names no core.
thread_local std::unique_ptr<PowerPC::CPUContext> t_context;
// The interpreter of the context above, for darling_ppc_interrupt, which a signal handler calls: the library is
// dlopen'ed and the default TLS model could call malloc, so this one is initial-exec.
__attribute__((tls_model("initial-exec"))) thread_local Interpreter* t_interrupt_target = nullptr;

// Dolphin interprets a block's first N runs before translating it (default 3), so a guest that runs a block once
// never executes JIT code. DARLING_PPC_INTERPRETED_HITS overrides it (the jit tests use 0). Mirrors the macOS copy in
// src/startup/mldr-macos/emu/ppc/darwin_ppc.cpp (DARWIN_PPC_INTERPRETED_HITS); keep the two in step.
void ApplyInterpretedHitsOverride()
{
	const char* hits = getenv("DARLING_PPC_INTERPRETED_HITS");
	if (hits == nullptr)
		return;
	char* end = nullptr;
	errno = 0;
	const unsigned long value = strtoul(hits, &end, 10);
	if (*hits == '\0' || *end != '\0' || errno != 0 || value > UINT32_MAX ||
		!PowerPC::CPUContext::SetDefaultInterpretedHits(static_cast<u32>(value)))
	{
		fprintf(stderr, "darling_ppc: DARLING_PPC_INTERPRETED_HITS=\"%s\" is not a valid hit count\n", hits);
		exit(70);
	}
}

PowerPC::CPUContext& ThisThreadContext()
{
	if (!t_context)
	{
		static std::once_flag hits_once;
		std::call_once(hits_once, ApplyInterpretedHitsOverride);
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

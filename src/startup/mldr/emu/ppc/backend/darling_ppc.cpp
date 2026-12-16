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
// DARLING_PPC_CORE chooses the core of (interpreter, cached or jit). The guest's memory is this process's low 4 GiB
// (base 0), and the JIT needs one inaccessible host page right after it, at 0x1_0000_0000 (the contract is in MMU.h of
// dolphin-ppc): the backend reserves it when the core is the JIT.
// The macOS host (emu/ppc/macos/ppc_host.c) reserves its own 4 GiB window instead.

#include "darling_ppc_common.h"

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>

#include <sys/mman.h>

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

void ApplyInterpretedHits()
{
	ApplyInterpretedHitsOverride("DARLING_PPC_INTERPRETED_HITS", "darling_ppc");
}

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

// The core every context uses, chosen once: DARLING_PPC_CORE, except that a JIT whose guard page cannot be reserved
// becomes the cached core.
PowerPC::CoreType g_core;

// The JIT's fastmem needs at least one inaccessible host page right after the guest's 4 GiB (base 0 + 2^32), so that
// an access that straddles the top of the guest faults there and is redone on the slow path instead of reaching
// whatever the host has mapped at 0x1_0000_0000 (see MMU.h in dolphin-ppc). Mirrors map_at in
// emu/emu_guest_alloc32.c: a kernel before 4.17 takes MAP_FIXED_NOREPLACE as a hint, so the address is checked.
void SelectCoreAndReserveGuardPage()
{
	g_core = PowerPC::SelectCore();
	if (g_core != PowerPC::CoreType::JIT)
		return;
	constexpr uintptr_t guard = uintptr_t{1} << 32;
	void* const page = mmap(reinterpret_cast<void*>(guard), 4096, PROT_NONE,
		MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	int error = errno;
	if (page != MAP_FAILED && reinterpret_cast<uintptr_t>(page) == guard)
		return;
	if (page != MAP_FAILED)
	{
		munmap(page, 4096);
		error = EEXIST;
	}
	std::fprintf(stderr,
		"darling_ppc: the guard page at 0x%lx after the guest's 4 GiB could not be reserved: %s (errno %d); "
		"running the cached interpreter instead of the JIT\n",
		static_cast<unsigned long>(guard), std::strerror(error), error);
	g_core = PowerPC::CoreType::CachedInterpreter;
}

PowerPC::CPUContext& ThisThreadContext()
{
	if (!t_context)
	{
		static std::once_flag hits_once, core_once;
		std::call_once(hits_once, ApplyInterpretedHits);
		std::call_once(core_once, SelectCoreAndReserveGuardPage);
		t_context = std::make_unique<PowerPC::CPUContext>(uintptr_t{0}, g_core);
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

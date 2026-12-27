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
// (base 0) unless darling_ppc_set_guest_base moved it, and the JIT needs one inaccessible host page right after it, at
// base + 2^32 (the contract is in MMU.h of dolphin-ppc): the backend reserves it when the core is the JIT and the caller
// does not own it.
// The macOS host (src/startup/mldr-macos/emu/ppc/ppc_host.c) reserves its own 4 GiB window instead.

#include "darling_ppc_common.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>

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

// The context of the calling thread, made by its first run and destroyed with the thread. The guest's memory is the
// 4 GiB at g_guest_base. SelectCore aborts on a DARLING_PPC_CORE that names no core.
thread_local std::unique_ptr<PowerPC::CPUContext> t_context;
// The interpreter of the context above, for darling_ppc_interrupt, which a signal handler calls: the library is
// dlopen'ed and the default TLS model could call malloc, so this one is initial-exec.
__attribute__((tls_model("initial-exec"))) thread_local Interpreter* t_interrupt_target = nullptr;

// The threads that run guest code, by the number darling_ppc_thread_id gives them, so that another thread can ask one
// for an interrupt (darling_ppc_interrupt_thread) without holding a pointer to a context that may be gone. A context
// leaves the table, under the lock, before it is destroyed.
std::mutex g_threads_lock;
std::unordered_map<uint64_t, Interpreter*> g_threads;
uint64_t g_next_thread_id = 1;
__attribute__((tls_model("initial-exec"))) thread_local uint64_t t_thread_id = 0;

// Takes the thread's context out of the table when the thread ends, before the context is destroyed (a thread_local
// is destroyed in the reverse order of its construction, and this one is constructed after the context)
struct ThreadRegistration
{
	uint64_t id = 0;
	~ThreadRegistration()
	{
		if (id == 0)
			return;
		std::lock_guard<std::mutex> lock(g_threads_lock);
		g_threads.erase(id);
	}
};
thread_local ThreadRegistration t_registration;

// Executions of a block that the interpreter runs before the block is translated. Programs run through Darling are
// mostly short, so much of their code runs only a few times; starting them costs less CPU time with a higher count than
// the library's default, and long computations run no slower.
constexpr u32 INTERPRETED_HITS = 12;

void ApplyInterpretedHits()
{
	const bool accepted = PowerPC::CPUContext::SetDefaultInterpretedHits(INTERPRETED_HITS);
	static_cast<void>(accepted);
	ApplyInterpretedHitsOverride("DARLING_PPC_INTERPRETED_HITS", "darling_ppc");
}

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

// The core every context uses, chosen once: DARLING_PPC_CORE, except that a JIT whose guard page cannot be reserved
// becomes the cached core.
PowerPC::CoreType g_core;
std::atomic<uintptr_t> g_guest_base{0};
bool g_caller_owns_guard = false;
bool g_base_locked = false;
std::atomic<bool> g_base_locked_fast{false};

// The JIT's fastmem needs at least one inaccessible host page right after the guest's 4 GiB (base + 2^32), so that
// an access that straddles the top of the guest faults there and is redone on the slow path instead of reaching
// whatever the host has mapped past the window (see MMU.h in dolphin-ppc). Mirrors map_at in
// emu/emu_guest_alloc32.c: a kernel before 4.17 takes MAP_FIXED_NOREPLACE as a hint, so the address is checked.
void SelectCoreAndReserveGuardPage(uintptr_t base, bool caller_owns_guard)
{
	g_core = PowerPC::SelectCore();
	if (g_core != PowerPC::CoreType::JIT)
		return;
	if (UINTPTR_MAX - base < (uintptr_t{1} << 32) + 4095)
	{
		std::fprintf(stderr,
			"darling_ppc: guest base 0x%lx overflows guard page address; "
			"running the cached interpreter instead of the JIT\n",
			static_cast<unsigned long>(base));
		g_core = PowerPC::CoreType::CachedInterpreter;
		return;
	}
	if (caller_owns_guard)
		return;
	const uintptr_t guard = base + (uintptr_t{1} << 32);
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

PowerPC::CPUContext& ThisThreadContext(bool altivec)
{
	if (!t_context)
	{
		static std::once_flag hits_once, core_once;
		uintptr_t base = 0;
		bool owns_guard = false;
		{
			std::lock_guard<std::mutex> lock(g_threads_lock);
			g_base_locked = true;
			base = g_guest_base.load(std::memory_order_relaxed);
			owns_guard = g_caller_owns_guard;
			g_base_locked_fast.store(true, std::memory_order_release);
		}
		std::call_once(hits_once, ApplyInterpretedHits);
		std::call_once(core_once, SelectCoreAndReserveGuardPage, base, owns_guard);
		t_context = std::make_unique<PowerPC::CPUContext>(base, g_core,
			PowerPC::CPUContext::DEFAULT_CODE_SIZE, altivec);
		t_interrupt_target = &t_context->GetInterpreter();
		std::lock_guard<std::mutex> lock(g_threads_lock);
		t_thread_id = g_next_thread_id++;
		t_registration.id = t_thread_id;
		g_threads[t_thread_id] = t_interrupt_target;
	}
	return *t_context;
}

// The part of [start, start + length) that intersects [base, base + 2^32) as guest offsets; false if empty.
bool GuestRange(uint64_t start, uint64_t length, u32* address, u32* clamped)
{
	if (length == 0)
		return false;
	uintptr_t base;
	if (g_base_locked_fast.load(std::memory_order_acquire))
	{
		base = g_guest_base.load(std::memory_order_relaxed);
	}
	else
	{
		std::lock_guard<std::mutex> lock(g_threads_lock);
		g_base_locked = true;
		base = g_guest_base.load(std::memory_order_relaxed);
		g_base_locked_fast.store(true, std::memory_order_release);
	}
	if (base == 0)
	{
		if (start > UINT32_MAX)
			return false;
		*address = static_cast<u32>(start);
		*clamped = static_cast<u32>(std::min<uint64_t>(length, UINT32_MAX));
		return true;
	}
	uint64_t off = 0, rem = length;
	if (start < base)
	{
		const uint64_t skip = base - start;
		if (length <= skip)
			return false;
		rem = length - skip;
	}
	else if (start - base <= UINT32_MAX)
	{
		off = start - base;
	}
	else
	{
		return false;
	}
	const uint64_t max_len = (uint64_t{UINT32_MAX} + 1) - off;
	*address = static_cast<u32>(off);
	*clamped = static_cast<u32>(std::min<uint64_t>(std::min<uint64_t>(rem, max_len), UINT32_MAX));
	return true;
}

}  // namespace

extern "C" __attribute__((visibility("default"))) int darling_ppc_set_guest_base(uintptr_t base, int caller_owns_guard)
{
	if (base != 0 && (base <= UINT32_MAX || (base & 4095) != 0 || UINTPTR_MAX - base < (uintptr_t{1} << 32) + 4095))
		return 0;
	const bool owns = caller_owns_guard != 0;
	std::lock_guard<std::mutex> lock(g_threads_lock);
	if (g_base_locked)
		return (base == g_guest_base.load(std::memory_order_relaxed) && owns == g_caller_owns_guard) ? 1 : 0;
	g_guest_base.store(base, std::memory_order_release);
	g_caller_owns_guard = owns;
	return 1;
}

extern "C" __attribute__((visibility("default"))) uintptr_t darling_ppc_guest_base(void)
{
	return g_guest_base.load(std::memory_order_acquire);
}

extern "C" __attribute__((visibility("default"))) uint32_t darling_ppc_abi_version(void)
{
	return EMU_PPC_BACKEND_ABI_VERSION;
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_run(emu_ppc_cpu* cpu,
	const emu_ppc_host_ops* ops)
{
	PowerPC::CPUContext& ctx = ThisThreadContext(cpu->ppc_model == EMU_PPC_CPU_MODEL_G4);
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

extern "C" __attribute__((visibility("default"))) uint64_t darling_ppc_thread_id(void)
{
	return t_thread_id;
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_interrupt_thread(uint64_t id)
{
	std::lock_guard<std::mutex> lock(g_threads_lock);
	const auto thread = g_threads.find(id);
	if (thread != g_threads.end())
		thread->second->RequestInterrupt();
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

extern "C" __attribute__((visibility("default"))) int darling_ppc_copy(void* dst, const void* src, size_t length)
{
	// a thread that never ran guest code may be the first to touch guest memory here
	InstallHostFaultHandler();
	struct Copy
	{
		void* dst;
		const void* src;
		size_t length;
	} copy{dst, src, length};
	// the fault handler only takes faults inside the guest's 4 GiB window, which is at the guest base
	const bool done = PowerPC::RunGuarded(
		g_guest_base.load(std::memory_order_acquire),
		[](void* arg) {
			const Copy* const c = static_cast<const Copy*>(arg);
			std::memcpy(c->dst, c->src, c->length);
		},
		&copy);
	return done ? 0 : -EFAULT;
}

extern "C" __attribute__((visibility("default"))) void darling_ppc_protect(uint64_t start, uint64_t length, int prot)
{
	u32 address, clamped;
	if (GuestRange(start, length, &address, &clamped))
		PowerPC::ProtectCode(address, clamped, prot);
}

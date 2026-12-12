/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The macOS host's counterpart of Darling's src/startup/mldr/emu/ppc/backend/darling_ppc.cpp (Copyright (C) 2026
 * Lubos Dolezel, GPL-3.0-or-later). The register conversion, the PowerPC::Host and the host fault handler are
 * shared with it through darling_ppc_common.h. What differs is where the guest's memory is: Darling's backend
 * hardcodes the guest base to 0 (the process's low 4 GiB), which arm64 macOS cannot give a process (__PAGEZERO is
 * 4 GiB), so here the guest's 4 GiB window sits at a host base address passed by the caller. The interrupt,
 * invalidate and protect entry points are left out (nothing here needs them yet). Engine's own test failures on
 * macOS: Linux-only tests (/proc/self/maps in TestSignalStack, /proc/self/statm) and one HostFault
 * g_fault_on_altstack failure, not investigated. */

#include "backend/darling_ppc_common.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "Core/PowerPC/CodeInvalidation.h"
#include "Core/PowerPC/CodeProtection.h"
#include "Core/PowerPC/CoreType.h"

namespace
{
using namespace darling_ppc_backend;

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
}  // namespace

extern "C" __attribute__((visibility("default"))) void darwin_ppc_run(uintptr_t base, emu_ppc_cpu* cpu,
	const emu_ppc_host_ops* ops)
{
	if (t_context && g_base != base)
		abort();
	g_base = base;
	// Dolphin interprets a block's first N runs before translating it (default 3), so a guest that runs
	// each block once never executes JIT code. DARWIN_PPC_INTERPRETED_HITS overrides it (tests use 0). Mirrored by
	// ApplyInterpretedHitsOverride in src/startup/mldr/emu/ppc/backend/darling_ppc.cpp; keep the two in step.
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

/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp, the helper that runs a PEF application: a PowerPC Mach-O program, built only for the ppc slice
   (cmake/darling_ppc.cmake). It is the POSIX host of cfm_host_posix.h with the call thunk of cfm_call.s. */
#include <stdint.h>
#include <stdio.h>

#include "cfm_fragments_carbon.h"
#include "cfm_host_posix.h"
#include "cfm_main.h"

#define CARBONCORE "/System/Library/Frameworks/CoreServices.framework/Versions/A/Frameworks/CarbonCore.framework/Versions/A/CarbonCore"

extern uint32_t cfm_call(const uint32_t *tvect, uint32_t arg);

static uint32_t call(uint32_t tvect, uint32_t arg)
{
	return cfm_call((const uint32_t *)(uintptr_t)tvect, arg);
}

int main(int argc, char **argv)
{
	/* static: the term routine of the program runs after main returns and may call GetSharedLibrary */
	static struct cfm_posix posix_state;
	static struct cfm_host host;
	static struct cfm_fragments fragments;
	uint32_t hook;

	cfm_posix_init(&posix_state, 0, call, &host);
	if (!cfm_fragments_init(&fragments, &host)) {
		fprintf(stderr, "LaunchCFMApp: cannot make the table of code fragment connections\n");
		return 1;
	}
	/* CarbonCore is found at its install path, so that LaunchCFMApp does not link it; a program without it can still run */
	if (host.open_library(host.ctx, CARBONCORE) && host.lookup(host.ctx, CARBONCORE, "__cfm_register_fragment_loader", &hook))
		cfm_fragments_register_with_carbon(&fragments, (cfm_register_loader_fn)(uintptr_t)hook);
	else
		fprintf(stderr, "LaunchCFMApp: CarbonCore has no loader hook: GetSharedLibrary and FindSymbol will fail\n");
	return cfm_main(argc, argv, &host, stderr);
}

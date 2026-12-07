/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp, the helper that runs a PEF application: a PowerPC Mach-O program, built only for the ppc slice
   (cmake/darling_ppc.cmake). It is the POSIX host of cfm_host_posix.h with the call thunk of cfm_call.s. */
#include <stdint.h>

#include "cfm_host_posix.h"
#include "cfm_main.h"

extern uint32_t cfm_call(const uint32_t *tvect, uint32_t arg);

static uint32_t call(uint32_t tvect, uint32_t arg)
{
	return cfm_call((const uint32_t *)(uintptr_t)tvect, arg);
}

int main(int argc, char **argv)
{
	static struct cfm_posix posix_state;
	struct cfm_host host;

	cfm_posix_init(&posix_state, 0, call, &host);
	return cfm_main(argc, argv, &host, stderr);
}

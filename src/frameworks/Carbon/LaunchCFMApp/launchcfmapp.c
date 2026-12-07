/* SPDX-License-Identifier: GPL-3.0-only */
/* LaunchCFMApp, the helper that runs a PEF application: a PowerPC Mach-O program, built only for the ppc slice
   (cmake/darling_ppc.cmake). It is the POSIX host of cfm_host_posix.h with the call thunk of cfm_call.s, and the bridge
   routines of cfm_bridge.h served by the gate of cfm_gate.h over the native environment of cfm_native.h. */
#include <stdint.h>
#include <stdio.h>

#include "cfm_gate.h"
#include "cfm_host_posix.h"
#include "cfm_main.h"
#include "cfm_native.h"

extern uint32_t cfm_call(const uint32_t *tvect, uint32_t arg);

static uint32_t call(uint32_t tvect, uint32_t arg)
{
	return cfm_call((const uint32_t *)(uintptr_t)tvect, arg);
}

int main(int argc, char **argv)
{
	/* static: a termination routine runs after main returns, and may call a bridge routine, which reaches all of these */
	static struct cfm_posix posix_state;
	static struct cfm_host host;
	static struct cfm_native native;
	const char *why;
	uint32_t dispatch;

	cfm_posix_init(&posix_state, 0, call, &host);
	why = cfm_native_init(&native, &host, cfm_native_find_in_toolbox, &host, argc > 1 ? argv[1] : NULL);
	if (why != NULL) {
		fprintf(stderr, "LaunchCFMApp: %s\n", why);
		return 1;
	}
	if (!cfm_posix_guest_address((const void *)(uintptr_t)cfm_gate_dispatch, &dispatch)) {
		fprintf(stderr, "LaunchCFMApp: the gate is not in 32-bit address space\n");
		return 1;
	}
	cfm_posix_set_bridge(&posix_state, &native.env, dispatch);
	return cfm_main(argc, argv, &host, stderr);
}

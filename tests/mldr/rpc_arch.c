// Copyright (C) 2026 Cristian Magherusan-Stanciu
//
// Host-side test of the architecture mldr names in its calls to darlingserver (rpc_arch.h): the guest's when the
// program runs through the emulator backend, the host's otherwise. Before this was shared, an aarch64 mldr named arm64
// for every program, so an i386, ppc or x86_64 guest got an arm64 task and the wrong layout for the Mach messages it
// receives (out-of-line descriptors, thread states).
#include <stdio.h>
#include <string.h>

// The enumerators of darlingserver's generated rpc.h, which this test does not need the submodule for. Only the names
// matter: rpc_arch.h returns them symbolically.
enum dserver_rpc_architecture {
	dserver_rpc_architecture_invalid,
	dserver_rpc_architecture_i386,
	dserver_rpc_architecture_x86_64,
	dserver_rpc_architecture_arm32,
	dserver_rpc_architecture_arm64,
	dserver_rpc_architecture_ppc,
};

#include "rpc_arch.h"

#if defined(__x86_64__)
#define HOST_ARCH dserver_rpc_architecture_x86_64
#elif defined(__aarch64__)
#define HOST_ARCH dserver_rpc_architecture_arm64
#endif

static int failures;
static void check(int actual, int expected, const char* what)
{
	int ok = actual == expected;
	printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
	if (!ok) {
		printf("  got %d, expected %d\n", actual, expected);
		failures++;
	}
}

int main(void)
{
	struct load_results lr;

	memset(&lr, 0, sizeof(lr));
	check(mldr_rpc_architecture_of(&lr), HOST_ARCH, "a program the host runs itself: the host's architecture");

	memset(&lr, 0, sizeof(lr));
	lr.emulated_i386 = true;
	check(mldr_rpc_architecture_of(&lr), dserver_rpc_architecture_i386, "an emulated i386 program: an i386 task");

	memset(&lr, 0, sizeof(lr));
	lr.emulated_ppc = true;
	check(mldr_rpc_architecture_of(&lr), dserver_rpc_architecture_ppc, "an emulated ppc program: a ppc task");

	memset(&lr, 0, sizeof(lr));
	lr.emulated_x86_64 = true;
	check(mldr_rpc_architecture_of(&lr), dserver_rpc_architecture_x86_64, "an emulated x86_64 program: an x86_64 task");

	memset(&lr, 0, sizeof(lr));
	lr.emulated_arm64 = true;
	check(mldr_rpc_architecture_of(&lr), dserver_rpc_architecture_arm64, "an emulated arm64 program: an arm64 task");

	return failures ? 1 : 0;
}

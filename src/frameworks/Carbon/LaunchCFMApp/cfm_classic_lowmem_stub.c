/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory window of the classic back end for a build that does not have it (no Multiversal submodule, so no generated address
   list): no window is registered and the launch goes on. Kept apart from cfm_classic_stub.c, so that a test that defines its own
   classic_launch does not pull the definition of the other from the archive. */
#include "classic_launch.h"

int classic_process_lowmem(const char *path, const struct cfm_host *host, FILE *err)
{
	(void)path; (void)host; (void)err;
	return 1;
}

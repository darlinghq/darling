/* SPDX-License-Identifier: GPL-3.0-only */
/* The low-memory window of the classic back end for a build that does not have it (no Multiversal submodule, so no generated address
   list): no window is registered and the launch goes on. Kept apart from cfm_classic_stub.c, so that a test that defines its own
   classic_launch does not pull the definition of the other from the archive. */
#include "classic_launch.h"

int classic_process_lowmem(const char *path, const struct cfm_host *host, int16_t app_refnum, FILE *err)
{
	(void)path; (void)host; (void)app_refnum; (void)err;
	return 1;
}

int classic_process_screen(const char *path, const struct cfm_file *file, const struct cfm_host *host, int carbon)
{
	(void)path; (void)file; (void)host; (void)carbon;
	return 0;
}

/* No generated list of traps: the trap tables are not built, and the address calls answer 0 */
#include "classic_toolbox.h"

const struct classic_tb_trap *classic_trap_list(size_t *count)
{
	*count = 0;
	return NULL;
}

/* SPDX-License-Identifier: GPL-3.0-only */
/* The trap call of the classic back end for a build that does not have the generated list of traps: none can be served for 68K code. Kept
   apart from cfm_classic_lowmem_stub.c, so that a test that links the real one does not pull this one from the archive. */
#include <stdio.h>

#include "classic_trapcall.h"

const char *classic_trapcall_name(uint16_t word, const uint32_t d[8])
{
	(void)word; (void)d;
	return NULL;
}

int classic_trapcall(const struct classic_trapcall_env *env, uint16_t word, uint32_t d[8], uint32_t a[8], uint32_t args_at,
	uint32_t *popped, char *why, size_t cap)
{
	(void)env; (void)d; (void)a; (void)args_at;
	*popped = 0;
	snprintf(why, cap, "the trap 0x%04x cannot be served: this build has no list of traps", (unsigned)word);
	return 0;
}

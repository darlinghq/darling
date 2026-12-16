/* SPDX-License-Identifier: GPL-3.0-only */
/* Probes low-4 GiB mmap directly so host tests skip only when the OS forbids it, not on cfm_host_posix regressions. */
#ifndef CFM_LOW_PROBE_H
#define CFM_LOW_PROBE_H

#include <stdint.h>
#include <stdio.h>
#include <sys/mman.h>

#include "cfm_host.h"

static inline int cfm_test_has_low_space(uintptr_t hint)
{
	void *m = mmap((void *)hint, CFM_PAGE_SIZE, PROT_NONE, MAP_PRIVATE | MAP_ANON, -1, 0);
	int ok = m == (void *)hint;

	if (m != MAP_FAILED)
		munmap(m, CFM_PAGE_SIZE);
	if (!ok)
		printf("SKIP: no low addresses to map the guest at\n");
	return ok;
}

#endif

/* SPDX-License-Identifier: GPL-3.0-only */
/* Pages of guest memory that hold code the launcher writes at run time: the reverse thunks of cfm_upp.h and the entries of
   cfm_gate.h. Each word is stored in big-endian order and flushed (cfm_host.h, flush) before its address is given out. */
#ifndef CFM_CODEPOOL_H
#define CFM_CODEPOOL_H

#include <stddef.h>

#include "cfm_host.h"

struct cfm_codepool {
	const struct cfm_host *host;
	uint8_t *page;  /* the page the next piece of code goes into; NULL before the first */
	uint32_t address, used;
};

void cfm_codepool_init(struct cfm_codepool *p, const struct cfm_host *host);

/* Stores the count words (from 1 to CFM_PAGE_SIZE / 4) at the next free place, which is word aligned, flushes them and puts
   their guest address in *address. A fresh page, readable, writable and executable, is mapped when the current one has no
   room. Nonzero on success; 0 if the host cannot give memory or has no flush, with nothing changed. Not thread safe: the
   caller serializes. */
int cfm_codepool_put(struct cfm_codepool *p, const uint32_t *words, unsigned count, uint32_t *address);

#endif

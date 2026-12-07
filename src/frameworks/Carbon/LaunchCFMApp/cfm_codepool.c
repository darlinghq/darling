/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_codepool.h"

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

void cfm_codepool_init(struct cfm_codepool *p, const struct cfm_host *host)
{
	p->host = host;
	p->page = NULL;
	p->address = p->used = 0;
}

int cfm_codepool_put(struct cfm_codepool *p, const uint32_t *words, unsigned count, uint32_t *address)
{
	uint32_t size;
	unsigned i;

	if (p->host->flush == NULL || count == 0 || count > CFM_PAGE_SIZE / 4)
		return 0;
	size = 4 * count;
	if (p->page == NULL || p->used + size > CFM_PAGE_SIZE) {
		uint8_t *page;
		uint32_t at;

		if (!p->host->map(p->host->ctx, CFM_PAGE_SIZE, &page, &at))
			return 0;
		if (!p->host->protect(p->host->ctx, page, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC))
			return 0;  /* the page stays mapped and unused: the seam has no unmap */
		p->page = page;
		p->address = at;
		p->used = 0;
	}
	for (i = 0; i < count; i++)
		put32(p->page + p->used + 4 * i, words[i]);
	*address = p->address + p->used;
	p->host->flush(p->host->ctx, *address, size);
	p->used += size;
	return 1;
}

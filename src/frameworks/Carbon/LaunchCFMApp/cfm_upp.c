/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_upp.h"

#include <stdlib.h>

static const uint32_t INSN_LIS_R12 = 0x3D800000, INSN_ORI_R12_R12 = 0x618C0000, INSN_LWZ_R0_0_R12 = 0x800C0000,
	INSN_LWZ_R2_4_R12 = 0x804C0004, INSN_MTCTR_R0 = 0x7C0903A6, INSN_BCTR = 0x4E800420;

void cfm_thunk_words(uint32_t tvect, uint32_t words[CFM_THUNK_WORDS])
{
	words[0] = INSN_LIS_R12 | (tvect >> 16);
	words[1] = INSN_ORI_R12_R12 | (tvect & 0xFFFFu);
	words[2] = INSN_LWZ_R0_0_R12;
	words[3] = INSN_LWZ_R2_4_R12;
	words[4] = INSN_MTCTR_R0;
	words[5] = INSN_BCTR;
}

int cfm_upp_init(struct cfm_upp *u, const struct cfm_host *host)
{
	if (host->flush == NULL || pthread_mutex_init(&u->lock, NULL) != 0)
		return 0;
	u->host = host;
	u->pool = NULL;
	u->pool_address = u->pool_used = 0;
	u->entries = NULL;
	u->count = u->capacity = 0;
	return 1;
}

void cfm_upp_destroy(struct cfm_upp *u)
{
	free(u->entries);
	pthread_mutex_destroy(&u->lock);
}

/* Room for one entry */
static int grow_entries(struct cfm_upp *u)
{
	size_t capacity = u->capacity != 0 ? 2 * u->capacity : 64;
	struct cfm_upp_entry *e;

	if (u->count < u->capacity)
		return 1;
	e = realloc(u->entries, capacity * sizeof *e);
	if (e == NULL)
		return 0;
	u->entries = e;
	u->capacity = capacity;
	return 1;
}

/* Room for one thunk in the pool: a fresh page, executable and writable, when the current one is full */
static int grow_pool(struct cfm_upp *u)
{
	uint8_t *page;
	uint32_t address;

	if (u->pool != NULL && u->pool_used + CFM_THUNK_SIZE <= CFM_PAGE_SIZE)
		return 1;
	if (!u->host->map(u->host->ctx, CFM_PAGE_SIZE, &page, &address))
		return 0;
	if (!u->host->protect(u->host->ctx, page, CFM_PAGE_SIZE, CFM_PROT_READ | CFM_PROT_WRITE | CFM_PROT_EXEC))
		return 0;  /* the page stays mapped and unused: the seam has no unmap */
	u->pool = page;
	u->pool_address = address;
	u->pool_used = 0;
	return 1;
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

int cfm_upp_thunk(struct cfm_upp *u, uint32_t tvect, uint32_t *thunk)
{
	uint32_t words[CFM_THUNK_WORDS], at;
	size_t i;
	int ok = 0;

	if (tvect == 0) {
		*thunk = 0;
		return 1;
	}
	pthread_mutex_lock(&u->lock);
	for (i = 0; i < u->count; i++)
		if (u->entries[i].tvect == tvect) {
			*thunk = u->entries[i].thunk;
			ok = 1;
			goto done;
		}
	if (!grow_entries(u) || !grow_pool(u))
		goto done;
	cfm_thunk_words(tvect, words);
	for (i = 0; i < CFM_THUNK_WORDS; i++)
		put32(u->pool + u->pool_used + 4 * i, words[i]);
	at = u->pool_address + u->pool_used;
	u->host->flush(u->host->ctx, at, CFM_THUNK_SIZE);
	u->pool_used += CFM_THUNK_SIZE;
	u->entries[u->count].tvect = tvect;
	u->entries[u->count++].thunk = at;
	*thunk = at;
	ok = 1;
done:
	pthread_mutex_unlock(&u->lock);
	return ok;
}

int cfm_upp_is_thunk(struct cfm_upp *u, uint32_t address)
{
	size_t i;
	int found = 0;

	pthread_mutex_lock(&u->lock);
	for (i = 0; i < u->count && !found; i++)
		found = u->entries[i].thunk == address;
	pthread_mutex_unlock(&u->lock);
	return found;
}

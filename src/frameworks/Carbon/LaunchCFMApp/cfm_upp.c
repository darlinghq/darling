/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_upp.h"

#include <stdlib.h>

static const uint32_t INSN_LIS_R12 = 0x3D800000, INSN_ORI_R12_R12 = 0x618C0000, INSN_LWZ_R0_0_R12 = 0x800C0000,
	INSN_LWZ_R2_4_R12 = 0x804C0004, INSN_MTCTR_R0 = 0x7C0903A6, INSN_BCTR = 0x4E800420;

void cfm_thunk_words(uint32_t tvect, uint32_t words[CFM_THUNK_WORDS])
{
	words[0] = CFM_THUNK_MARKER;
	words[1] = INSN_LIS_R12 | (tvect >> 16);
	words[2] = INSN_ORI_R12_R12 | (tvect & 0xFFFFu);
	words[3] = INSN_LWZ_R0_0_R12;
	words[4] = INSN_LWZ_R2_4_R12;
	words[5] = INSN_MTCTR_R0;
	words[6] = INSN_BCTR;
}

void cfm_thunk_words_through(uint32_t tvect, uint32_t entry, uint32_t words[CFM_THUNK_WORDS])
{
	enum { INSN_LIS_R11 = 0x3D600000, INSN_ORI_R11_R11 = 0x616B0000, INSN_MTCTR_R11 = 0x7D6903A6 };

	cfm_thunk_words(tvect, words);
	words[3] = INSN_LIS_R11 | (entry >> 16);
	words[4] = INSN_ORI_R11_R11 | (entry & 0xFFFFu);
	words[5] = INSN_MTCTR_R11;
}

int cfm_upp_init(struct cfm_upp *u, const struct cfm_host *host)
{
	if (host->flush == NULL || pthread_mutex_init(&u->lock, NULL) != 0)
		return 0;
	u->host = host;
	cfm_codepool_init(&u->pool, host);
	u->entries = NULL;
	u->count = u->capacity = 0;
	u->entry = 0;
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
	if (!grow_entries(u))
		goto done;
	if (u->entry != 0)
		cfm_thunk_words_through(tvect, u->entry, words);
	else
		cfm_thunk_words(tvect, words);
	if (!cfm_codepool_put(&u->pool, words, CFM_THUNK_WORDS, &at))
		goto done;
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

uint32_t cfm_upp_static_descriptor_vector(const uint8_t *b)
{
	enum { GO_MIXED_MODE_TRAP = 0xAAFE, ISA_OFFSET = 17, ISA_POWERPC = 1, DESCRIPTOR_VECTOR_OFFSET = 20 };

	if (((uint32_t) b[0] << 8 | b[1]) != GO_MIXED_MODE_TRAP || b[ISA_OFFSET] != ISA_POWERPC)
		return 0;
	return (uint32_t) b[DESCRIPTOR_VECTOR_OFFSET] << 24 | (uint32_t) b[DESCRIPTOR_VECTOR_OFFSET + 1] << 16 | (uint32_t) b[DESCRIPTOR_VECTOR_OFFSET + 2] << 8 | b[DESCRIPTOR_VECTOR_OFFSET + 3];
}

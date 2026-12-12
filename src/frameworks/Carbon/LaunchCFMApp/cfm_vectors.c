/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_vectors.h"

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24);
	p[1] = (uint8_t)(v >> 16);
	p[2] = (uint8_t)(v >> 8);
	p[3] = (uint8_t)v;
}

int cfm_vectors_init(struct cfm_vectors *v)
{
	v->used = 0;
	return pthread_mutex_init(&v->lock, NULL) == 0;
}

int cfm_vector_of(struct cfm_vectors *v, const struct cfm_host *host, uint32_t code, uint32_t *vector)
{
	uint8_t *words;
	uint32_t at;
	unsigned i;
	int ok;

	if (host->alloc_tvect == NULL)
		return 0;
	pthread_mutex_lock(&v->lock);
	for (i = 0; i < v->used; i++)
		if (v->code[i] == code) {
			*vector = v->vector[i];
			pthread_mutex_unlock(&v->lock);
			return 1;
		}
	ok = host->alloc_tvect(host->ctx, &words, &at);
	if (ok) {
		put32(words, code);
		put32(words + 4, 0);
		if (v->used < CFM_VECTOR_KNOWN) {
			v->code[v->used] = code;
			v->vector[v->used] = at;
			v->used++;
		}
		*vector = at;
	}
	pthread_mutex_unlock(&v->lock);
	return ok;
}

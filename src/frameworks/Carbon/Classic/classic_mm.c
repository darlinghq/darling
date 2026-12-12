/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_mm.h"

struct world {
	uint32_t start, length, a5;
};

static struct world worlds[CLASSIC_MM_MAX_WORLDS];
static unsigned world_count;

int classic_mm_register_world(uint32_t data_start, uint32_t length, uint32_t a5)
{
	unsigned i;
	uint64_t end = (uint64_t)data_start + length;

	if (length == 0 || end > 0x100000000ull || world_count == CLASSIC_MM_MAX_WORLDS)
		return 0;
	for (i = 0; i < world_count; i++)
		if (data_start < worlds[i].start + (uint64_t)worlds[i].length && worlds[i].start < end)
			return 0;
	worlds[world_count].start = data_start;
	worlds[world_count].length = length;
	worlds[world_count].a5 = a5;
	world_count++;
	return 1;
}

static const struct world *world_of(uint32_t address)
{
	unsigned i;

	for (i = 0; i < world_count; i++)
		if (address >= worlds[i].start && address - worlds[i].start < worlds[i].length)
			return &worlds[i];
	return NULL;
}

/* What a 68k record's procDescriptor is: a vector (*vector = 1, target filled), code (0) or half prepared (an error) */
static enum classic_mm_status classify(cfm_rd_read read, void *ctx, uint32_t proc, struct classic_mm_target *t, int *vector)
{
	const struct world *w = (proc & 1) == 0 ? world_of(proc) : NULL;
	uint32_t code, a5;

	*vector = 0;
	if (w == NULL) {
		t->pc = proc; t->a1 = 0; t->cframe = 0;
		return CLASSIC_MM_OK;
	}
	/* the vector (two longs) has to lie wholly in its world, whose A5 its second long holds */
	if ((uint64_t)proc + 8 > (uint64_t)w->start + w->length || !read(ctx, proc, 4, &code) || !read(ctx, proc + 4, 4, &a5) || a5 != w->a5)
		return CLASSIC_MM_ERR_HALF_PREPARED;
	t->pc = code; t->a1 = proc + 4; t->cframe = 1;
	*vector = 1;
	return CLASSIC_MM_OK;
}

enum classic_mm_status classic_mm_resolve(cfm_rd_read read, void *ctx, uint32_t upp, struct classic_mm_target *out)
{
	struct cfm_rd_record r;
	struct classic_mm_target t, first, vec;
	unsigned n, known = 0, n68 = 0, nvec = 0;
	uint32_t word;
	int rc, is_vector;

	/* not a RoutineDescriptor (or not readable: the engine faults on the call itself): a classic 68k pointer, RT 6-5, 6-6 */
	if (!read(ctx, upp, 2, &word) || word != CFM_RD_TRAP_WORD) {
		out->pc = upp; out->a1 = 0; out->cframe = 0;
		return CLASSIC_MM_OK;
	}
	for (n = 0; (rc = cfm_rd_nth(read, ctx, upp, n, &r)) == 1; n++) {
		enum classic_mm_status st;

		if (r.isa != CFM_ISA_M68K && r.isa != CFM_ISA_POWERPC)
			continue;
		known++;
		if (r.isa != CFM_ISA_M68K)
			continue;
		if ((st = classify(read, ctx, r.proc, &t, &is_vector)) != CLASSIC_MM_OK)
			return st;
		if (n68++ == 0)
			first = t;
		if (is_vector && nvec++ == 0)
			vec = t;
	}
	if (rc < 0 || known == 0)
		return CLASSIC_MM_ERR_RECORD;
	if (n68 == 0)
		return CLASSIC_MM_ERR_POWERPC;
	/* several 68k records: a CFM-68K plus a classic 68k resource, RT 7-6 (the vector); more than one vector, or none, is the
	   selector-dispatched form (RoutineRecord.selector) */
	if (n68 > 1 && nvec != 1)
		return CLASSIC_MM_ERR_AMBIGUOUS;
	*out = n68 == 1 ? first : vec;
	return CLASSIC_MM_OK;
}

const char *classic_mm_message(enum classic_mm_status status)
{
	switch (status) {
	case CLASSIC_MM_OK: return "ok";
	case CLASSIC_MM_ERR_RECORD: return "Mixed Mode: a routine descriptor that cannot be read";
	case CLASSIC_MM_ERR_POWERPC: return "Mixed Mode: a routine descriptor of a PowerPC routine called from 68k code";
	case CLASSIC_MM_ERR_AMBIGUOUS: return "Mixed Mode: a routine descriptor with several 68k records that are not one CFM-68K vector and classic code (selector-dispatched) is not supported";
	case CLASSIC_MM_ERR_HALF_PREPARED: return "Mixed Mode: a transition vector inside a CFM-68K data section that does not lie in it or hold that section's A5";
	}
	return "Mixed Mode: unknown failure";
}

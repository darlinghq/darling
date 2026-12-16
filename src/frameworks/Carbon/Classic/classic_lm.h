/* SPDX-License-Identifier: GPL-3.0-only */
/* LMGet and LMSet over the low-memory block for the globals the classic layer reads and writes itself (plan task M3s).
   The names and sizes are checked against the generated list (tools/classic-gen, every Multiversal defs file) when the
   accessors are bound, so a name Multiversal lacks or sizes differently fails there and not as a store to a made-up
   address. Darling's own LMGetMemErr and LMSetMemErr (MacMemory.h) are the only real LM functions on master; these have a
   classic_ prefix so that they never collide with the Carbon ones in the ppc slice. Values are guest byte order. */
#ifndef CLASSIC_LM_H
#define CLASSIC_LM_H

#include <stdint.h>

#include "classic_be.h"
#include "classic_image.h"

/* X(name, size in bytes, C type) */
#define CLASSIC_LM_GLOBALS(X) \
	X(MemErr, 2, int16_t) \
	X(ResErr, 2, int16_t) \
	X(CurMap, 2, int16_t) \
	X(SysMap, 2, int16_t) \
	X(ResLoad, 1, uint8_t) \
	X(HeapEnd, 4, uint32_t) \
	X(TheZone, 4, uint32_t) \
	X(ApplZone, 4, uint32_t) \
	X(SysZone, 4, uint32_t) \
	X(ApplLimit, 4, uint32_t)

struct classic_lm {
	uint8_t *block;  /* the host address of low-memory address 0 */
#define CLASSIC_LM_FIELD(name, size, type) uint16_t name##_at;
	CLASSIC_LM_GLOBALS(CLASSIC_LM_FIELD)
#undef CLASSIC_LM_FIELD
};

/* Resolves every global above against the generated list. */
enum classic_status classic_lm_bind(struct classic_lm *lm, uint8_t *block, struct classic_error *err);

#define CLASSIC_LM_ACCESSOR(name, size, type) \
	static inline type classic_LMGet##name(const struct classic_lm *lm) \
	{ const uint8_t *p = lm->block + lm->name##_at; \
		return (type)(size == 1 ? p[0] : size == 2 ? classic_get16(p) : classic_get32(p)); } \
	static inline void classic_LMSet##name(struct classic_lm *lm, type v) \
	{ uint8_t *p = lm->block + lm->name##_at; \
		if (size == 1) p[0] = (uint8_t)v; else if (size == 2) classic_put16(p, (uint16_t)v); else classic_put32(p, (uint32_t)v); }
CLASSIC_LM_GLOBALS(CLASSIC_LM_ACCESSOR)
#undef CLASSIC_LM_ACCESSOR

#endif

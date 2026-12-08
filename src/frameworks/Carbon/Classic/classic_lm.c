/* SPDX-License-Identifier: GPL-3.0-only */
#include "classic_internal.h"
#include "classic_lm.h"

enum classic_status classic_lm_bind(struct classic_lm *lm, uint8_t *block, struct classic_error *err)
{
	uint32_t at;

	lm->block = block;
#define CLASSIC_LM_BIND(name, size, type) \
	if (classic_lowmem_address(#name, size, &at, err) != CLASSIC_OK) \
		return err->status; \
	lm->name##_at = (uint16_t)at;
	CLASSIC_LM_GLOBALS(CLASSIC_LM_BIND)
#undef CLASSIC_LM_BIND
	return CLASSIC_OK;
}

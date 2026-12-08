/* SPDX-License-Identifier: GPL-3.0-only */
#include "cfm_qd.h"

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v;
}

void cfm_qd_init(uint8_t block[CFM_QD_SPAN], const struct cfm_qd_source *src)
{
	put32(block + CFM_QD_AT_RANDSEED, 1);
	src->screen_bits(src->ctx, block + CFM_QD_AT_SCREENBITS);
	src->arrow(src->ctx, block + CFM_QD_AT_ARROW);
	src->pattern(src->ctx, CFM_QD_DKGRAY, block + CFM_QD_AT_DKGRAY);
	src->pattern(src->ctx, CFM_QD_LTGRAY, block + CFM_QD_AT_LTGRAY);
	src->pattern(src->ctx, CFM_QD_GRAY, block + CFM_QD_AT_GRAY);
	src->pattern(src->ctx, CFM_QD_BLACK, block + CFM_QD_AT_BLACK);
	src->pattern(src->ctx, CFM_QD_WHITE, block + CFM_QD_AT_WHITE);
	put32(block + CFM_QD_AT_THEPORT, src->the_port(src->ctx));
}

/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* See classic_fixconv.h. */
#include "classic_fixconv.h"

#include <math.h>
#include <string.h>

#include "classic_be.h"

#define EXTENDED_BIAS 16383

void classic_put_extended(uint8_t out[10], double value)
{
	int exponent, i;
	uint64_t significand;
	double fraction;

	memset(out, 0, 10);
	if (value == 0.0)
		return;
	fraction = frexp(fabs(value), &exponent);  /* [0.5, 1) times 2^exponent */
	significand = (uint64_t)ldexp(fraction, 64);  /* 2^63 to 2^64: the integer bit set */
	exponent += EXTENDED_BIAS - 1;
	out[0] = (uint8_t)((value < 0.0 ? 0x80 : 0) | (exponent >> 8));
	out[1] = (uint8_t)exponent;
	for (i = 0; i < 8; i++)
		out[2 + i] = (uint8_t)(significand >> (56 - 8 * i));
}

double classic_get_extended(const uint8_t in[10])
{
	int exponent = ((in[0] & 0x7F) << 8) | in[1], i;
	uint64_t significand = 0;
	double value;

	for (i = 0; i < 8; i++)
		significand = significand << 8 | in[2 + i];
	if (exponent == 0x7FFF)
		value = (significand << 1) == 0 ? INFINITY : NAN;
	else
		value = ldexp((double)significand, (exponent == 0 ? 1 : exponent) - EXTENDED_BIAS - 63);
	return (in[0] & 0x80) ? -value : value;
}

int classic_fixconv(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word, const struct classic_fixconv_ops *ops)
{
	uint8_t *sp;

	if (word < 0xA843u || word > 0xA846u)
		return 0;
	sp = cg_host(env, cg_a(regs, 7));
	if (word == 0xA843u || word == 0xA845u) {
		int32_t number = (int32_t)classic_get32(sp + 4);

		classic_put_extended(cg_host(env, classic_get32(sp + 8)), word == 0xA843u ? ops->fix2x(number) : ops->frac2x(number));
		cg_rts(env, regs, 4);
	} else {
		double value = classic_get_extended(cg_host(env, classic_get32(sp + 4)));

		classic_put32(sp + 8, (uint32_t)(word == 0xA844u ? ops->x2fix(value) : ops->x2frac(value)));
		cg_rts(env, regs, 4);
	}
	return 1;
}

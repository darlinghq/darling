/* SPDX-License-Identifier: GPL-3.0-only */
/* Copyright (C) 2026 Lubos Dolezel */
/* The conversions of the Toolbox Utilities between Fixed or Fract and a SANE extended number: _Fix2X (0xA843), _X2Fix (0xA844), _Frac2X (0xA845)
   and _X2Frac (0xA846) (Inside Macintosh: More Macintosh Toolbox, Toolbox Utilities, "Fixed-Point Arithmetic").
   Fix2X and Frac2X are SANE-style stack calls: the address of the extended result is pushed first and the number last, so the number is on
   top of the stack, above the address, and the trap pops the number and leaves the address for the caller to pop, as a Pascal function with a result that does not fit a register does. X2Fix and X2Frac are Pascal functions that take the extended number by address:
   the result slot is pushed first, then the address, and the trap pops the address and leaves the result. The extended number is the 80-bit SANE format of 10 bytes (sign and 15-bit exponent in the
   first two bytes, then the 64-bit significand with its integer bit written out), as the 68881 stores one in the first 10 of its 12 bytes.

   The value is Darling's Fix2X, Frac2X, X2Fix or X2Frac of CarbonCore, which the caller gives in `ops` (a double on one side). */
#ifndef CLASSIC_FIXCONV_H
#define CLASSIC_FIXCONV_H

#include <stdint.h>

#include "classic_glue.h"

struct classic_fixconv_ops {
	double (*fix2x)(int32_t fixed);
	double (*frac2x)(int32_t fract);
	int32_t (*x2fix)(double value);
	int32_t (*x2frac)(double value);
};

/* The 10 bytes of the extended number of a double that is finite (an integer over 2^N does not occur here) */
void classic_put_extended(uint8_t out[10], double value);

/* The double of the 10 bytes of an extended number (a NaN or infinity gives one) */
double classic_get_extended(const uint8_t in[10]);

/* Serves word 0xA843 to 0xA846 on the registers and returns 1 (the caller returns from the trap with RTS); returns 0 for any other word, leaving
   the registers alone. */
int classic_fixconv(const struct classic_glue_env *env, struct classic_regs *regs, uint16_t word, const struct classic_fixconv_ops *ops);

#endif

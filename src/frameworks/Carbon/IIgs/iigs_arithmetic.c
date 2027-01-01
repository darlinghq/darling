// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The arithmetic tool sets in Darling: Integer Math takes its functions from CarbonCore.

#include "iigs_math.h"

#include <CoreServices/CoreServices.h>

static int32_t sine(int32_t angle)
{
	return FracSin(angle);
}

static int32_t cosine(int32_t angle)
{
	return FracCos(angle);
}

static int32_t root(int32_t value)
{
	return FracSqrt(value);
}

static int32_t arctangent(int32_t x, int32_t y)
{
	return FixATan2(x, y);
}

bool iigs_arithmetic_register(struct iigs_math *math, struct iigs_sane *sane, struct iigs_dispatch *dispatch)
{
	*math = (struct iigs_math){.sine = sine, .cosine = cosine, .root = root, .arctangent = arctangent};
	return iigs_math_register(math, dispatch) && iigs_sane_register(sane, dispatch);
}

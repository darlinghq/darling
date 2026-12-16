/*
 * Copyright (C) 2026 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdint.h>

uint64_t mixed_args(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h,
	int8_t i, double f1, double f2, double f3, double f4, double f5, double f6, double f7, double f8,
	int16_t j, float f9, uint64_t k)
{
	return a + 2 * b + 3 * c + 4 * d + 5 * e + 6 * f + 7 * g + 8 * h +
		(uint64_t)(100 * (f1 + 2 * f2 + 3 * f3 + 4 * f4 + 5 * f5 + 6 * f6 + 7 * f7 + 8 * f8 + 9 * f9)) +
		(uint64_t)(-32 * i - j) + k;
}

const char* greeting(int present)
{
	return present ? "Darwin ARM64 guest" : 0;
}

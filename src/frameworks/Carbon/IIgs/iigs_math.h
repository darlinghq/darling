// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Lubos Dolezel
//
// The two arithmetic tool sets, Integer Math ($0B) and SANE ($0A). They have no arithmetic of their own beyond integers: the
// trigonometric functions are those of the fixed point package of the Macintosh, and SANE is that of the 68k emulation.
#ifndef IIGS_MATH_H
#define IIGS_MATH_H

#include "iigs_dispatch.h"
#include "iigs_sane_packages.h"

/* The embedder sets the functions: FracSin, FracCos and FracSqrt of the Macintosh, and FixATan2, the angle of the point (x, y) */
struct iigs_math {
	int32_t (*sine)(int32_t angle);
	int32_t (*cosine)(int32_t angle);
	int32_t (*root)(int32_t value);
	int32_t (*arctangent)(int32_t x, int32_t y);
	bool active;
};
bool iigs_math_register(struct iigs_math *math, struct iigs_dispatch *dispatch);

struct iigs_sane {
	bool active;
	uint16_t page;        /* the direct page that SANEStartUp got */
	uint16_t environment; /* kept here while there is no page */
	uint32_t halt;
	/* What the call that a halt handler interrupted answers. A handler cannot call SANE (Toolbox Reference 2, chapter 18), so there is one. */
	struct {
		uint16_t x, y;
		uint8_t mask, status;
		unsigned bytes;
	} pending;
};
bool iigs_sane_register(struct iigs_sane *sane, struct iigs_dispatch *dispatch);

/* In Darling: both, with the functions of CarbonCore */
bool iigs_arithmetic_register(struct iigs_math *math, struct iigs_sane *sane, struct iigs_dispatch *dispatch);

#endif

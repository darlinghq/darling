/*
 * Copyright (C) 2026 Lubos Dolezel
 *
 * The second compilation of fpmacros.c for the ppc slice: its BUILDING_FOR_CARBONCORE_LEGACY part, __inf, the double infinity of
 * MathLib's fp.h (INFINITY). The Intel slices get it from their legacy build of the library; the ppc slice compiles the PowerPC sources
 * once, without the macro, which gives only the other part (__inff, the classification calls).
 */
#define BUILDING_FOR_CARBONCORE_LEGACY 1
#include "fpmacros.c"

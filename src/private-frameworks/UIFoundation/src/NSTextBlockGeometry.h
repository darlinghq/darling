/*
 * Copyright (C) 2027 Lubos Dolezel
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef DARLING_NSTEXTBLOCKGEOMETRY_H
#define DARLING_NSTEXTBLOCKGEOMETRY_H

#include <stddef.h>

static inline double NSTextBlockResolveValue(double value, int percentage, double available) {
    return percentage ? available * (value / 100.0) : value;
}

static inline double NSTextBlockConstrainDimension(double value, double minimum, double maximum) {
    if (maximum > 0 && value > maximum)
        value = maximum;
    if (value < minimum)
        value = minimum;
    return value > 0 ? value : 0;
}

static inline int NSTextBlockColumnInterval(size_t columns, size_t start, size_t span,
                                            double width, double *offset, double *extent) {
    if (columns == 0 || start >= columns || span == 0)
        return 0;
    if (span > columns - start)
        span = columns - start;
    *offset = width * ((double) start / columns);
    *extent = width * ((double) span / columns);
    return 1;
}

#endif

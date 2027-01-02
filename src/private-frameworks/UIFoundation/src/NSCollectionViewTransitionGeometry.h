/*
 * This file is part of Darling.
 *
 * Copyright (C) 2027 Lubos Dolezel
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#ifndef NS_COLLECTION_VIEW_TRANSITION_GEOMETRY_H
#define NS_COLLECTION_VIEW_TRANSITION_GEOMETRY_H

static inline double NSCollectionInterpolate(double start, double end, double progress)
{
    if (progress <= 0)
        return start;
    if (progress >= 1)
        return end;
    return start * (1 - progress) + end * progress;
}

typedef struct {
    double x, y, width, height;
} NSCollectionTransitionRect;

static inline NSCollectionTransitionRect NSCollectionInterpolateRect(NSCollectionTransitionRect start,
                                                                       NSCollectionTransitionRect end,
                                                                       double progress)
{
    NSCollectionTransitionRect result = {
        NSCollectionInterpolate(start.x, end.x, progress),
        NSCollectionInterpolate(start.y, end.y, progress),
        NSCollectionInterpolate(start.width, end.width, progress),
        NSCollectionInterpolate(start.height, end.height, progress)
    };
    return result;
}

#endif

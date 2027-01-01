/* Copyright (C) 2026 Lubos Dolezel

 This file is part of Darling.

 Darling is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Darling is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Darling.  If not, see <http://www.gnu.org/licenses/>.
*/

#ifndef MPSGraphImToColMSL_h
#define MPSGraphImToColMSL_h

#include "MPSGraphMSL.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    MPSGraphColumnBatch, MPSGraphColumnChannel,
    MPSGraphColumnKernelY, MPSGraphColumnKernelX,
    MPSGraphColumnBlockY, MPSGraphColumnBlockX,
    MPSGraphColumnAxisCount,
};

typedef struct MPSGraphImToColParams {
    uint32_t count;
    uint32_t threads;
    uint32_t columnSize[MPSGraphColumnAxisCount];
    uint32_t columnStride[MPSGraphColumnAxisCount];
    uint32_t imageHeight, imageWidth, imageChannels;
    uint32_t channelsLast;
    uint32_t strideY, strideX, dilationY, dilationX, padTop, padLeft;
} MPSGraphImToColParams;

// Shape and packed strides of the column tensor, described using logical axes.
__attribute__((visibility("hidden"))) int MPSGraphColumnLayout(const int64_t *sizes, int64_t shape[3],
                                                              uint32_t *strides);
// Resolve a single unknown factor of each known column dimension.
__attribute__((visibility("hidden"))) int MPSGraphColumnResolve(int64_t *sizes, const int64_t shape[3]);
__attribute__((visibility("hidden"))) uint32_t MPSGraphImToColThreads(int fold, MPSGraphImToColParams *p);
// Input at 0, output at 1, params at 2. Function: mpsgraph_columns.
__attribute__((visibility("hidden"))) char *MPSGraphMSLImToCol(int fold, uint32_t type);

#ifdef __cplusplus
}
#endif

#endif /* MPSGraphImToColMSL_h */

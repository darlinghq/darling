/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// Strided-slice geometry, shared by the slice operation and its gradient.

#ifndef MPSGraphSlice_h
#define MPSGraphSlice_h

#import "MPSGraphKernel.h"

typedef struct SliceGeometry {
    int32_t rank;              // rank before squeezing
    int64_t start[MPSGRAPH_MAX_RANK];
    int64_t step[MPSGRAPH_MAX_RANK];
    int64_t length[MPSGRAPH_MAX_RANK];
    BOOL squeeze[MPSGRAPH_MAX_RANK];
} SliceGeometry;

// Reads the slice attributes of op ("starts", "ends", "strides" and the masks) for an input of type in.
__attribute__((visibility("hidden")))
BOOL MPSGraphSliceGeometry(MPSGraphOperation * _Nonnull op, const MPSGraphTypeInfo * _Nonnull in,
                           SliceGeometry * _Nonnull g, NSError * _Nullable * _Nullable error);

#endif /* MPSGraphSlice_h */

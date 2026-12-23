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

// MSL for MPSGraphMatrixMultiplicationOps: one thread per output element, batched, with the batch
// dimensions of either operand broadcast.

#include "MPSGraphMSL.h"
#include "MPSGraphMSLInternal.h"

char *MPSGraphMSLMatMul(uint32_t aType, uint32_t bType, uint32_t outputType)
{
    const char *aStorage = MPSGraphMSLStorageType(aType);
    const char *bStorage = MPSGraphMSLStorageType(bType);
    const char *outStorage = MPSGraphMSLStorageType(outputType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(aType);
    if (aStorage == NULL || bStorage == NULL || outStorage == NULL || cls == MPSGraphTypeClassBool ||
        cls == MPSGraphTypeClassUnsupported)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s CT;\n\n"
        "struct Params {\n"
        "    uint count;\n"
        "    uint M;\n"
        "    uint N;\n"
        "    uint K;\n"
        "    uint batchRank;\n"
        "    uint batchShape[%d];\n"
        "    uint aBatchStride[%d];\n"
        "    uint bBatchStride[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_matmul(\n"
        "    device const %s *a [[buffer(0)]],\n"
        "    device const %s *b [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint n = gid %% p.N;\n"
        "    uint rest = gid / p.N;\n"
        "    uint m = rest %% p.M;\n"
        "    rest = rest / p.M;\n"
        "    uint ao = 0;\n"
        "    uint bo = 0;\n"
        "    for (uint k = p.batchRank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rest %% p.batchShape[d];\n"
        "        rest = rest / p.batchShape[d];\n"
        "        ao += co * p.aBatchStride[d];\n"
        "        bo += co * p.bBatchStride[d];\n"
        "    }\n"
        "    ao += m * p.K;\n"
        "    bo += n;\n"
        "    CT acc = CT(0);\n"
        "    for (uint k = 0; k < p.K; k++) {\n"
        "        acc += CT(a[ao + k]) * CT(b[bo + k * p.N]);\n"
        "    }\n"
        "    out[gid] = ",
        MPSGraphMSLComputeType(aType), MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK,
        aStorage, bStorage, outStorage);
    MPSGraphMSLAppendStore(&t, outputType, "acc");
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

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

// MSL for MPSGraphReductionOps: one thread per output element walks the reduced dimensions.

#include "MPSGraphMSL.h"
#include "MPSGraphMSLInternal.h"

#include <stdlib.h>

char *MPSGraphMSLReduce(MPSGraphReduceOp op, uint32_t inputType, uint32_t outputType)
{
    const char *inStorage = MPSGraphMSLStorageType(inputType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(inputType);
    if (inStorage == NULL || MPSGraphMSLStorageType(outputType) == NULL || op >= MPSGraphReduceOpCount)
        return NULL;

    int logical = op == MPSGraphReduceAnd || op == MPSGraphReduceOr;
    int isFloat = cls == MPSGraphTypeClassFloat;
    if (!logical && cls == MPSGraphTypeClassBool)
        return NULL;
    const char *computeType = logical ? "bool" : MPSGraphMSLComputeType(inputType);
    const char *identity = "CT(0)";
    const char *combine = NULL;
    int argument = 0;
    if (computeType == NULL)
        return NULL;
    switch (op) {
        case MPSGraphReduceSum: combine = "acc = acc + v;"; break;
        case MPSGraphReduceProduct: combine = "acc = acc * v;"; identity = "CT(1)"; break;
        case MPSGraphReduceMax: combine = isFloat ? "acc = fmax(acc, v);" : "acc = max(acc, v);"; break;
        case MPSGraphReduceMin: combine = isFloat ? "acc = fmin(acc, v);" : "acc = min(acc, v);"; break;
        case MPSGraphReduceMaxPropagateNaN:
            combine = isFloat ? "acc = (isnan(acc) || isnan(v)) ? (acc + v) : fmax(acc, v);" : "acc = max(acc, v);";
            break;
        case MPSGraphReduceMinPropagateNaN:
            combine = isFloat ? "acc = (isnan(acc) || isnan(v)) ? (acc + v) : fmin(acc, v);" : "acc = min(acc, v);";
            break;
        case MPSGraphReduceArgMax: combine = "if (v > acc) { acc = v; best = r; }"; argument = 1; break;
        case MPSGraphReduceArgMin: combine = "if (v < acc) { acc = v; best = r; }"; argument = 1; break;
        case MPSGraphReduceAnd: combine = "acc = acc && v;"; identity = "true"; break;
        case MPSGraphReduceOr: combine = "acc = acc || v;"; identity = "false"; break;
        default: return NULL;
    }

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s CT;\n\n"
        "struct Params {\n"
        "    uint outCount;\n"
        "    uint rank;\n"
        "    uint redCount;\n"
        "    uint redRank;\n"
        "    uint outShape[%d];\n"
        "    uint inStride[%d];\n"
        "    uint redShape[%d];\n"
        "    uint redStride[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_reduce(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.outCount) return;\n"
        "    uint rem = gid;\n"
        "    uint base = 0;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.outShape[d];\n"
        "        rem = rem / p.outShape[d];\n"
        "        base += co * p.inStride[d];\n"
        "    }\n"
        "    if (p.redCount == 0) {\n"
        "        out[gid] = ",
        computeType, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK,
        inStorage, MPSGraphMSLStorageType(outputType));
    MPSGraphMSLAppendStore(&t, outputType, argument ? "0" : identity);
    MPSGraphMSLAppend(&t,
        ";\n"
        "        return;\n"
        "    }\n"
        "    CT acc = CT(in[base]);\n"
        "    uint best = 0;\n"
        "    for (uint r = 1; r < p.redCount; r++) {\n"
        "        uint rr = r;\n"
        "        uint off = base;\n"
        "        for (uint k = p.redRank; k > 0; k--) {\n"
        "            uint d = k - 1;\n"
        "            uint co = rr %% p.redShape[d];\n"
        "            rr = rr / p.redShape[d];\n"
        "            off += co * p.redStride[d];\n"
        "        }\n"
        "        CT v = CT(in[off]);\n"
        "        %s\n"
        "    }\n"
        "    out[gid] = ",
        combine);
    MPSGraphMSLAppendStore(&t, outputType, argument ? "best" : "acc");
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

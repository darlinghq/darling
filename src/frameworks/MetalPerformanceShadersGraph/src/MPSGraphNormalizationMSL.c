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

// MSL for the normalization operations: moments (reductions that keep the reduced dimensions with
// length 1) and the elementwise normalization and its input gradient over broadcast operands.

#include "MPSGraphImageMSL.h"
#include "MPSGraphMSLInternal.h"

char *MPSGraphMSLMoment(uint32_t mode, uint32_t type)
{
    static const unsigned inputCounts[MPSGraphMomentModeCount] = { 1, 1, 2, 1, 4 };
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat || mode >= MPSGraphMomentModeCount)
        return NULL;
    unsigned inputs = inputCounts[mode];

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint outCount;\n"
        "    uint rank;\n"
        "    uint redCount;\n"
        "    uint redRank;\n"
        "    float epsilon;\n"
        "    uint outShape[%d];\n"
        "    uint inStride[%d];\n"
        "    uint redShape[%d];\n"
        "    uint redStride[%d];\n"
        "    uint auxStride0[%d];\n"
        "    uint auxStride1[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_moment(\n",
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK,
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK);
    for (unsigned i = 0; i < inputs; i++)
        MPSGraphMSLAppend(&t, "    device const %s *in%u [[buffer(%u)]],\n", storage, i, i);
    MPSGraphMSLAppend(&t,
        "    device %s *out [[buffer(%u)]],\n"
        "    constant Params &p [[buffer(%u)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.outCount) return;\n"
        "    uint rem = gid;\n"
        "    uint base = 0;\n"
        "    uint aux0 = 0;\n"
        "    uint aux1 = 0;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.outShape[d];\n"
        "        rem /= p.outShape[d];\n"
        "        base += co * p.inStride[d];\n"
        "        aux0 += co * p.auxStride0[d];\n"
        "        aux1 += co * p.auxStride1[d];\n"
        "    }\n"
        "    float sum = 0.0f;\n"
        "    float squares = 0.0f;\n"
        "    float mean = 0.0f;\n"
        "    float scale = 1.0f;\n",
        storage, inputs, inputs + 1);
    if (mode == MPSGraphMomentVarianceMean)
        MPSGraphMSLAppend(&t, "    mean = float(in1[aux0]);\n");
    else if (mode == MPSGraphMomentGammaGradient)
        MPSGraphMSLAppend(&t,
            "    mean = float(in2[aux0]);\n"
            "    scale = 1.0f / sqrt(float(in3[aux1]) + p.epsilon);\n");
    // the variance without a given mean takes one pass for the mean first
    MPSGraphMSLAppend(&t,
        "    for (uint pass = %u; pass < 2; pass++) {\n"
        "        for (uint r = 0; r < p.redCount; r++) {\n"
        "            uint rr = r;\n"
        "            uint off = base;\n"
        "            for (uint k = p.redRank; k > 0; k--) {\n"
        "                uint d = k - 1;\n"
        "                uint co = rr %% p.redShape[d];\n"
        "                rr /= p.redShape[d];\n"
        "                off += co * p.redStride[d];\n"
        "            }\n"
        "            float v = float(in0[off]);\n",
        mode == MPSGraphMomentVariance ? 0u : 1u);
    if (mode == MPSGraphMomentGammaGradient)
        MPSGraphMSLAppend(&t, "            v = v * (float(in1[off]) - mean) * scale;\n");
    MPSGraphMSLAppend(&t,
        "            if (pass == 0) sum += v;\n"
        "            else squares += %s;\n"
        "        }\n"
        "        if (pass == 0) mean = sum / float(p.redCount);\n"
        "    }\n",
        (mode == MPSGraphMomentVariance || mode == MPSGraphMomentVarianceMean) ? "(v - mean) * (v - mean)" : "v");
    if (mode == MPSGraphMomentMean || mode == MPSGraphMomentVariance || mode == MPSGraphMomentVarianceMean)
        MPSGraphMSLAppend(&t, "    out[gid] = %s(squares / float(p.redCount));\n}\n", storage);
    else
        MPSGraphMSLAppend(&t, "    out[gid] = %s(squares);\n}\n", storage);
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLNormalize(int gradient, uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat)
        return NULL;
    unsigned inputs = gradient ? 7 : 5;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    float epsilon;\n"
        "    float inverseCount;\n"
        "    uint shape[%d];\n"
        "    uint stride[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_normalize(\n",
        MPSGRAPH_MAX_RANK, MPSGRAPH_NORM_MAX_INPUTS * MPSGRAPH_MAX_RANK);
    for (unsigned i = 0; i < inputs; i++)
        MPSGraphMSLAppend(&t, "    device const %s *in%u [[buffer(%u)]],\n", storage, i, i);
    MPSGraphMSLAppend(&t,
        "    device %s *out [[buffer(%u)]],\n"
        "    constant Params &p [[buffer(%u)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n",
        storage, inputs, inputs + 1);
    for (unsigned i = 0; i < inputs; i++)
        MPSGraphMSLAppend(&t, "    uint i%u = 0;\n", i);
    MPSGraphMSLAppend(&t,
        "    uint rem = gid;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.shape[d];\n"
        "        rem /= p.shape[d];\n");
    for (unsigned i = 0; i < inputs; i++)
        MPSGraphMSLAppend(&t, "        i%u += co * p.stride[%u + d];\n", i, i * MPSGRAPH_MAX_RANK);
    MPSGraphMSLAppend(&t, "    }\n");
    if (!gradient) {
        MPSGraphMSLAppend(&t,
            "    float xhat = (float(in0[i0]) - float(in1[i1])) / sqrt(float(in2[i2]) + p.epsilon);\n"
            "    out[gid] = %s(float(in3[i3]) * xhat + float(in4[i4]));\n"
            "}\n", storage);
    } else {
        // dL/dx = gamma / s * (g - betaGrad / N - xhat * gammaGrad / N), s = sqrt(variance + eps):
        // the chain rule through the mean and variance of the N elements
        MPSGraphMSLAppend(&t,
            "    float inv = 1.0f / sqrt(float(in3[i3]) + p.epsilon);\n"
            "    float xhat = (float(in1[i1]) - float(in2[i2])) * inv;\n"
            "    float d = float(in0[i0]) - (float(in6[i6]) + xhat * float(in5[i5])) * p.inverseCount;\n"
            "    out[gid] = %s(float(in4[i4]) * inv * d);\n"
            "}\n", storage);
    }
    return MPSGraphMSLFinish(&t);
}

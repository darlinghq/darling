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

// MSL for the pooling operations and their gradients: a window over every dimension of the tensor
// (size 1 where the dimension is not pooled), one thread per element of the result.

#include "MPSGraphImageMSL.h"
#include "MPSGraphMSLInternal.h"

// Declares, for output coordinates oc[], the value v of the window's reduction: best (max), its
// window/input position, the sum (or sum of squares) and the number of elements inside the input.
static void appendWindow(MPSGraphMSLText *t, const char *source)
{
    MPSGraphMSLAppend(t,
        "        float best = -INFINITY;\n"
        "        uint bestAt = 0;\n"
        "        uint bestTap = 0;\n"
        "        float sum = 0.0f;\n"
        "        uint valid = 0;\n"
        "        uint taps = 1;\n"
        "        for (uint d = 0; d < p.rank; d++) taps *= p.kernelSize[d];\n"
        "        for (uint tap = 0; tap < taps; tap++) {\n"
        "            uint tr = tap;\n"
        "            uint at = 0;\n"
        "            uint mul = 1;\n"
        "            bool inside = true;\n"
        "            for (uint k = p.rank; k > 0; k--) {\n"
        "                uint d = k - 1;\n"
        "                uint kc = tr %% p.kernelSize[d];\n"
        "                tr /= p.kernelSize[d];\n"
        "                int q = int(oc[d] * p.stride[d]) - int(p.padLo[d]) + int(kc * p.dilation[d]);\n"
        "                if (q < 0 || q >= int(p.inShape[d])) { inside = false; } else { at += uint(q) * mul; }\n"
        "                mul *= p.inShape[d];\n"
        "            }\n"
        "            if (!inside) continue;\n"
        "            float v = float(%s[at]);\n"
        "            if (valid == 0 || v > best) { best = v; bestAt = at; bestTap = tap; }\n"
        "            sum += SQUARE ? v * v : v;\n"
        "            valid++;\n"
        "        }\n", source);
}

// Turns bestAt/bestTap into the index the descriptor's mode asks for.
static void appendIndex(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t,
        "        uint ir = p.localIndex != 0 ? bestTap : bestAt;\n"
        "        uint index = 0;\n"
        "        uint im = 1;\n"
        "        for (uint k = p.rank; k > p.rank - p.flatDims; k--) {\n"
        "            uint d = k - 1;\n"
        "            uint len = p.localIndex != 0 ? p.kernelSize[d] : p.inShape[d];\n"
        "            index += (ir %% len) * im;\n"
        "            ir /= len;\n"
        "            im *= len;\n"
        "        }\n");
}

char *MPSGraphMSLPool(uint32_t mode, uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat || mode >= MPSGraphPoolModeCount)
        return NULL;
    int gradient = mode >= MPSGraphPoolMaxGradient;
    int square = mode == MPSGraphPoolL2 || mode == MPSGraphPoolL2Gradient;
    const char *outStorage = mode == MPSGraphPoolMaxIndex ? "int" : storage;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "#define SQUARE %s\n\n"
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    uint includeZeros;\n"
        "    uint flatDims;\n"
        "    uint localIndex;\n"
        "    uint inShape[%d];\n"
        "    uint outShape[%d];\n"
        "    uint kernelSize[%d];\n"
        "    uint stride[%d];\n"
        "    uint dilation[%d];\n"
        "    uint padLo[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_pool(\n",
        square ? "true" : "false", MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK,
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK);
    if (!gradient) {
        MPSGraphMSLAppend(&t,
            "    device const %s *in [[buffer(0)]],\n"
            "    device %s *out [[buffer(1)]],\n"
            "    constant Params &p [[buffer(2)]],\n", storage, outStorage);
    } else {
        MPSGraphMSLAppend(&t,
            "    device const %s *grad [[buffer(0)]],\n"
            "    device const %s *in [[buffer(1)]],\n"
            "    device %s *out [[buffer(2)]],\n"
            "    constant Params &p [[buffer(3)]],\n",
            storage, mode == MPSGraphPoolMaxIndexedGradient ? "int" : storage, storage);
    }
    MPSGraphMSLAppend(&t,
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n");

    if (!gradient) {
        MPSGraphMSLAppend(&t,
            "    uint oc[%d];\n"
            "    uint rem = gid;\n"
            "    for (uint k = p.rank; k > 0; k--) { oc[k - 1] = rem %% p.outShape[k - 1]; rem /= p.outShape[k - 1]; }\n"
            "    {\n", MPSGRAPH_MAX_RANK);
        appendWindow(&t, "in");
        switch (mode) {
            case MPSGraphPoolMax:
                MPSGraphMSLAppend(&t, "        out[gid] = %s(valid != 0 ? best : 0.0f);\n", storage);
                break;
            case MPSGraphPoolAverage:
                MPSGraphMSLAppend(&t,
                    "        uint n = p.includeZeros != 0 ? taps : valid;\n"
                    "        out[gid] = %s(n != 0 ? sum / float(n) : 0.0f);\n", storage);
                break;
            case MPSGraphPoolL2:
                MPSGraphMSLAppend(&t, "        out[gid] = %s(sqrt(sum));\n", storage);
                break;
            default:
                appendIndex(&t);
                MPSGraphMSLAppend(&t, "        out[gid] = int(index);\n");
                break;
        }
        MPSGraphMSLAppend(&t, "    }\n}\n");
        return MPSGraphMSLFinish(&t);
    }

    // Gradients: the thread's element xc of the input collects from every window that holds it.
    MPSGraphMSLAppend(&t,
        "    uint xc[%d];\n"
        "    uint rem = gid;\n"
        "    for (uint k = p.rank; k > 0; k--) { xc[k - 1] = rem %% p.inShape[k - 1]; rem /= p.inShape[k - 1]; }\n"
        "    uint taps0 = 1;\n"
        "    for (uint d = 0; d < p.rank; d++) taps0 *= p.kernelSize[d];\n"
        "    float acc = 0.0f;\n"
        "    for (uint t0 = 0; t0 < taps0; t0++) {\n"
        "        uint oc[%d];\n"
        "        uint tr0 = t0;\n"
        "        uint yo = 0;\n"
        "        uint ym = 1;\n"
        "        bool covered = true;\n"
        "        for (uint k = p.rank; k > 0; k--) {\n"
        "            uint d = k - 1;\n"
        "            uint kc = tr0 %% p.kernelSize[d];\n"
        "            tr0 /= p.kernelSize[d];\n"
        "            int q = int(xc[d]) + int(p.padLo[d]) - int(kc * p.dilation[d]);\n"
        "            oc[d] = 0;\n"
        "            if (q < 0 || q %% int(p.stride[d]) != 0 || q / int(p.stride[d]) >= int(p.outShape[d])) {\n"
        "                covered = false;\n"
        "            } else {\n"
        "                oc[d] = uint(q) / p.stride[d];\n"
        "            }\n"
        "            yo += oc[d] * ym;\n"
        "            ym *= p.outShape[d];\n"
        "        }\n"
        "        if (!covered) continue;\n", MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK);
    if (mode == MPSGraphPoolMaxIndexedGradient) {
        // the window position of this element, flattened the way the forward pass did
        MPSGraphMSLAppend(&t,
            "        uint bestAt = gid;\n"
            "        uint bestTap = t0;\n");
        appendIndex(&t);
        MPSGraphMSLAppend(&t, "        if (uint(in[yo]) == index) acc += float(grad[yo]);\n");
    } else {
        appendWindow(&t, "in");
        if (mode == MPSGraphPoolMaxGradient)
            MPSGraphMSLAppend(&t, "        if (bestAt == gid) acc += float(grad[yo]);\n");
        else if (mode == MPSGraphPoolAverageGradient)
            MPSGraphMSLAppend(&t,
                "        acc += float(grad[yo]) / float(p.includeZeros != 0 ? taps : valid);\n");
        else
            MPSGraphMSLAppend(&t,
                "        if (sum > 0.0f) acc += float(grad[yo]) * float(in[gid]) / sqrt(sum);\n");
    }
    MPSGraphMSLAppend(&t,
        "    }\n"
        "    out[gid] = %s(acc);\n"
        "}\n", storage);
    return MPSGraphMSLFinish(&t);
}

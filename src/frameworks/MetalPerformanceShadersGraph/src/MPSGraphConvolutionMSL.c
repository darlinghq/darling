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

// MSL for the convolution operations: one thread per element of the output of the pass.

#include "MPSGraphImageMSL.h"
#include "MPSGraphMSLInternal.h"

char *MPSGraphMSLConvolution(uint32_t mode, uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat || mode > MPSGraphConvWeightsGradient)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint batch;\n"
        "    uint groups;\n"
        "    uint outPerGroup;\n"
        "    uint inPerGroup;\n"
        "    uint depthwise;\n"
        "    uint shiftedFilter;\n"
        "    uint inSize[3];\n"
        "    uint outSize[3];\n"
        "    uint kernelSize[3];\n"
        "    uint stride[3];\n"
        "    uint dilation[3];\n"
        "    uint padLo[3];\n"
        "    uint xStride[5];\n"
        "    uint yStride[5];\n"
        "    uint wStride[5];\n"
        "};\n\n"
        "kernel void mpsgraph_conv(\n"
        "    device const %s *a [[buffer(0)]],\n"
        "    device const %s *b [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rest = gid;\n"
        "    float acc = 0.0f;\n", storage, storage, storage);

    if (mode == MPSGraphConvForward) {
        // a = x, b = w
        MPSGraphMSLAppend(&t,
            "    int pos[3];\n"
            "    for (uint k = 3; k > 0; k--) { pos[k - 1] = int(rest %% p.outSize[k - 1]); rest /= p.outSize[k - 1]; }\n"
            "    uint channels = p.outPerGroup * p.groups;\n"
            "    uint co = rest %% channels;\n"
            "    uint n = rest / channels;\n"
            "    uint g = co / p.outPerGroup;\n"
            "    uint m = co %% p.outPerGroup;\n"
            "    uint taps = p.kernelSize[0] * p.kernelSize[1] * p.kernelSize[2];\n"
            "    for (uint tap = 0; tap < taps; tap++) {\n"
            "        uint tr = tap;\n"
            "        uint xo = 0;\n"
            "        uint wo = 0;\n"
            "        bool inside = true;\n"
            "        for (uint k = 3; k > 0; k--) {\n"
            "            uint d = k - 1;\n"
            "            uint kc = tr %% p.kernelSize[d];\n"
            "            tr /= p.kernelSize[d];\n"
            "            int q = pos[d] * int(p.stride[d]) - int(p.padLo[d]) + int(kc * p.dilation[d]);\n"
            "            if (q < 0 || q >= int(p.inSize[d])) { inside = false; } else { xo += uint(q) * p.xStride[d + 2]; }\n"
            "            wo += kc * p.wStride[d + 2];\n"
            "        }\n"
            "        if (!inside) continue;\n"
            "        for (uint j = 0; j < p.inPerGroup; j++) {\n"
            "            uint wi = p.depthwise != 0 ? g : j;\n"
            "            uint wc = p.depthwise != 0 ? m : co;\n"
            "            acc += float(a[n * p.xStride[0] + (g * p.inPerGroup + j) * p.xStride[1] + xo]) *\n"
            "                   float(b[wc * p.wStride[0] + wi * p.wStride[1] + wo]);\n"
            "        }\n"
            "    }\n"
            "    uint yo = n * p.yStride[0] + co * p.yStride[1];\n"
            "    for (uint d = 0; d < 3; d++) yo += uint(pos[d]) * p.yStride[d + 2];\n"
            "    out[yo] = %s(acc);\n"
            "}\n", storage);
    } else if (mode == MPSGraphConvDataGradient) {
        // a = gradient (y shaped), b = w
        MPSGraphMSLAppend(&t,
            "    int pos[3];\n"
            "    for (uint k = 3; k > 0; k--) { pos[k - 1] = int(rest %% p.inSize[k - 1]); rest /= p.inSize[k - 1]; }\n"
            "    uint channels = p.inPerGroup * p.groups;\n"
            "    uint ci = rest %% channels;\n"
            "    uint n = rest / channels;\n"
            "    uint g = ci / p.inPerGroup;\n"
            "    uint j = ci %% p.inPerGroup;\n"
            "    uint taps = p.kernelSize[0] * p.kernelSize[1] * p.kernelSize[2];\n"
            "    for (uint tap = 0; tap < taps; tap++) {\n"
            "        uint tr = tap;\n"
            "        uint yo = 0;\n"
            "        uint wo = 0;\n"
            "        bool inside = true;\n"
            "        for (uint k = 3; k > 0; k--) {\n"
            "            uint d = k - 1;\n"
            "            uint kc = tr %% p.kernelSize[d];\n"
            "            tr /= p.kernelSize[d];\n"
            "            int q = pos[d] + int(p.padLo[d]) - int(kc * p.dilation[d]);\n"
            "            if (q < 0 || q %% int(p.stride[d]) != 0 || q / int(p.stride[d]) >= int(p.outSize[d])) {\n"
            "                inside = false;\n"
            "            } else {\n"
            "                yo += uint(q / int(p.stride[d])) * p.yStride[d + 2];\n"
            "            }\n"
            "            wo += kc * p.wStride[d + 2];\n"
            "        }\n"
            "        if (!inside) continue;\n"
            "        for (uint m = 0; m < p.outPerGroup; m++) {\n"
            "            uint co = g * p.outPerGroup + m;\n"
            "            uint wi = p.depthwise != 0 ? g : j;\n"
            "            uint wc = p.depthwise != 0 ? m : co;\n"
            "            acc += float(a[n * p.yStride[0] + co * p.yStride[1] + yo]) *\n"
            "                   float(b[wc * p.wStride[0] + wi * p.wStride[1] + wo]);\n"
            "        }\n"
            "    }\n"
            "    uint xo = n * p.xStride[0] + ci * p.xStride[1];\n"
            "    for (uint d = 0; d < 3; d++) xo += uint(pos[d]) * p.xStride[d + 2];\n"
            "    out[xo] = %s(acc);\n"
            "}\n", storage);
    } else {
        // a = gradient (y shaped), b = x
        MPSGraphMSLAppend(&t,
            "    uint kc[3];\n"
            "    for (uint k = 3; k > 0; k--) { kc[k - 1] = rest %% p.kernelSize[k - 1]; rest /= p.kernelSize[k - 1]; }\n"
            "    uint wiCount = p.depthwise != 0 ? p.groups : p.inPerGroup;\n"
            "    uint wi = rest %% wiCount;\n"
            "    uint wc = rest / wiCount;\n"
            "    uint g = p.depthwise != 0 ? wi : wc / p.outPerGroup;\n"
            "    uint co = p.depthwise != 0 ? wi * p.outPerGroup + wc : wc;\n"
            "    uint ci = p.depthwise != 0 ? wi : g * p.inPerGroup + wi;\n"
            // weights [m][c] take the gradient of output channel c + m and the input it came from
            "    if (p.shiftedFilter != 0) { co = wi + wc; ci = co / p.outPerGroup; }\n"
            "    uint outputs = p.outSize[0] * p.outSize[1] * p.outSize[2];\n"
            "    for (uint n = 0; n < p.batch; n++) {\n"
            "        for (uint o = 0; o < outputs; o++) {\n"
            "            uint orest = o;\n"
            "            uint yo = 0;\n"
            "            uint xo = 0;\n"
            "            bool inside = true;\n"
            "            for (uint k = 3; k > 0; k--) {\n"
            "                uint d = k - 1;\n"
            "                uint oc = orest %% p.outSize[d];\n"
            "                orest /= p.outSize[d];\n"
            "                int q = int(oc * p.stride[d]) - int(p.padLo[d]) + int(kc[d] * p.dilation[d]);\n"
            "                if (q < 0 || q >= int(p.inSize[d])) { inside = false; } else { xo += uint(q) * p.xStride[d + 2]; }\n"
            "                yo += oc * p.yStride[d + 2];\n"
            "            }\n"
            "            if (!inside) continue;\n"
            "            acc += float(a[n * p.yStride[0] + co * p.yStride[1] + yo]) *\n"
            "                   float(b[n * p.xStride[0] + ci * p.xStride[1] + xo]);\n"
            "        }\n"
            "    }\n"
            "    uint index = wc * p.wStride[0] + wi * p.wStride[1];\n"
            "    for (uint d = 0; d < 3; d++) index += kc[d] * p.wStride[d + 2];\n"
            "    out[index] = %s(acc);\n"
            "}\n", storage);
    }
    return MPSGraphMSLFinish(&t);
}

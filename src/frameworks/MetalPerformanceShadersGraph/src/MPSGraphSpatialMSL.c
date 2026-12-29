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

// MSL for padding, resizing, grid sampling and stencils.

#include "MPSGraphImageMSL.h"
#include "MPSGraphMSLInternal.h"

// Maps a coordinate q outside [0, len) back into the input for the padding modes that repeat it
// (MPSGraphPaddingMode numbers). Returns -1 where the constant applies; *sign is -1 where an
// anti-periodic extension negates the value.
static void appendBoundary(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t,
        "static inline int mpsgraph_boundary(int q, int len, uint mode, thread float *sign) {\n"
        "    if (q >= 0 && q < len) return q;\n"
        "    if (mode == 0u || mode == 4u) return -1;\n"
        "    if (mode == 3u) return q < 0 ? 0 : len - 1;\n"
        "    if (len == 1) return 0;\n"
        "    if (mode == 2u) {\n"
        "        int period = 2 * len;\n"
        "        int r = ((q %% period) + period) %% period;\n"
        "        return r < len ? r : period - 1 - r;\n"
        "    }\n"
        "    if (mode == 1u) {\n"
        "        int period = 2 * len - 2;\n"
        "        int r = ((q %% period) + period) %% period;\n"
        "        return r < len ? r : period - r;\n"
        "    }\n"
        // periodic with the two end points identified, as the documented example x[-2] -> x[len-3] implies
        "    int span = len - 1;\n"
        "    int r = ((q %% span) + span) %% span;\n"
        "    int turns = (q - r) / span;\n"
        "    if (mode == 6u && (turns & 1) != 0) *sign = -*sign;\n"
        "    return r;\n"
        "}\n\n");
}

char *MPSGraphMSLPad(uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendBoundary(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    uint mode;\n"
        "    float constantValue;\n"
        "    uint inShape[%d];\n"
        "    uint outShape[%d];\n"
        "    int padLo[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_pad(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rem = gid;\n"
        "    uint at = 0;\n"
        "    uint mul = 1;\n"
        "    float sign = 1.0f;\n"
        "    bool outside = false;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        int co = int(rem %% p.outShape[d]) - p.padLo[d];\n"
        "        rem /= p.outShape[d];\n"
        "        int q = mpsgraph_boundary(co, int(p.inShape[d]), p.mode, &sign);\n"
        "        if (q < 0) { outside = true; } else { at += uint(q) * mul; }\n"
        "        mul *= p.inShape[d];\n"
        "    }\n"
        "    if (outside) out[gid] = ",
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, storage, storage);
    MPSGraphMSLAppendStore(&t, type, "p.mode == 4u ? 0.0f : p.constantValue");
    MPSGraphMSLAppend(&t, ";\n    else if (sign < 0.0f) out[gid] = ");
    MPSGraphMSLAppendStore(&t, type, type == MPSGraphDTBool ? "in[at]" : "-in[at]");
    MPSGraphMSLAppend(&t, ";\n    else out[gid] = in[at];\n}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLAxis(uint32_t kind, uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat || kind >= MPSGraphAxisModeCount)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendBoundary(&t);
    // the two source positions of destination index i and the weight of the second
    MPSGraphMSLAppend(&t,
        "static inline void mpsgraph_source(float s, int len, uint bilinear, uint rounding,\n"
        "                                   thread int *i0, thread int *i1, thread float *f) {\n"
        "    float limit = float(len - 1);\n"
        "    if (bilinear != 0u) {\n"
        "        s = clamp(s, 0.0f, limit);\n"
        "        float low = floor(s);\n"
        "        *i0 = int(low);\n"
        "        *i1 = min(int(low) + 1, len - 1);\n"
        "        *f = s - low;\n"
        "        return;\n"
        "    }\n"
        "    float low = floor(s);\n"
        "    float frac = s - low;\n"
        "    bool up;\n"
        "    if (rounding == 0u) up = frac >= 0.5f;\n"
        "    else if (rounding == 1u) up = frac > 0.5f;\n"
        "    else if (rounding == 2u) up = frac > 0.0f;\n"
        "    else if (rounding == 3u) up = false;\n"
        "    else if (rounding == 4u) up = frac > 0.5f || (frac == 0.5f && fmod(low, 2.0f) != 0.0f);\n"
        "    else up = frac > 0.5f || (frac == 0.5f && fmod(low, 2.0f) == 0.0f);\n"
        "    float r = clamp(low + (up ? 1.0f : 0.0f), 0.0f, limit);\n"
        "    *i0 = int(r);\n"
        "    *i1 = int(r);\n"
        "    *f = 0.0f;\n"
        "}\n\n"
        "struct Params {\n"
        "    uint count;\n"
        "    uint before;\n"
        "    uint after;\n"
        "    uint inLength;\n"
        "    uint outLength;\n"
        "    uint mode;\n"
        "    uint rounding;\n"
        "    int padLo;\n"
        "    float scale;\n"
        "    float offset;\n"
        "};\n\n"
        "kernel void mpsgraph_axis(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint inner = gid %% p.after;\n"
        "    uint rest = gid / p.after;\n"
        "    uint c = rest %% p.outLength;\n"
        "    uint base = (rest / p.outLength) * p.inLength * p.after + inner;\n"
        "    float acc = 0.0f;\n",
        storage, storage);
    switch (kind) {
        case MPSGraphAxisPadGradient:
            // out is the unpadded source, in the padded shape
            MPSGraphMSLAppend(&t,
                "    for (uint i = 0; i < p.inLength; i++) {\n"
                "        float sign = 1.0f;\n"
                "        int q = mpsgraph_boundary(int(i) - p.padLo, int(p.outLength), p.mode, &sign);\n"
                "        if (q == int(c)) acc += sign * float(in[base + i * p.after]);\n"
                "    }\n");
            break;
        case MPSGraphAxisResize:
            MPSGraphMSLAppend(&t,
                "    int i0, i1;\n"
                "    float f;\n"
                "    mpsgraph_source(float(c) * p.scale + p.offset, int(p.inLength), p.mode, p.rounding, &i0, &i1, &f);\n"
                "    acc = float(in[base + uint(i0) * p.after]);\n"
                "    if (f != 0.0f) acc += f * (float(in[base + uint(i1) * p.after]) - acc);\n");
            break;
        default:
            // the adjoint of resizing: in is the gradient of the resized tensor
            MPSGraphMSLAppend(&t,
                "    for (uint i = 0; i < p.inLength; i++) {\n"
                "        int i0, i1;\n"
                "        float f;\n"
                "        mpsgraph_source(float(i) * p.scale + p.offset, int(p.outLength), p.mode, p.rounding, &i0, &i1, &f);\n"
                "        float w = 0.0f;\n"
                "        if (i0 == int(c)) w += 1.0f - f;\n"
                "        if (i1 == int(c)) w += f;\n"
                "        acc += w * float(in[base + i * p.after]);\n"
                "    }\n");
            break;
    }
    MPSGraphMSLAppend(&t, "    out[gid] = %s(acc);\n}\n", storage);
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLSample(uint32_t type, uint32_t coordinateType)
{
    const char *storage = MPSGraphMSLStorageType(type);
    const char *coordinates = MPSGraphMSLStorageType(coordinateType);
    if (storage == NULL || coordinates == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat
        || MPSGraphTypeClassOf(coordinateType) != MPSGraphTypeClassFloat)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendBoundary(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint batch;\n"
        "    uint channels;\n"
        "    uint outHeight;\n"
        "    uint outWidth;\n"
        "    uint inHeight;\n"
        "    uint inWidth;\n"
        "    uint xStride[4];\n"
        "    uint yStride[4];\n"
        "    uint normalizeCoordinates;\n"
        "    uint relativeCoordinates;\n"
        "    uint alignCorners;\n"
        "    uint paddingMode;\n"
        "    uint bilinear;\n"
        "    uint rounding;\n"
        "    float constantValue;\n"
        "};\n\n"
        "static inline float mpsgraph_pixel(float u, uint index, uint len, uint outLen, constant Params &p) {\n"
        "    float base = 0.0f;\n"
        "    if (p.normalizeCoordinates != 0u) {\n"
        "        if (p.relativeCoordinates != 0u) {\n"
        "            base = p.alignCorners != 0u ? (outLen > 1u ? 2.0f * float(index) / float(outLen - 1u) - 1.0f : 0.0f)\n"
        "                                        : (2.0f * float(index) + 1.0f) / float(outLen) - 1.0f;\n"
        "        }\n"
        "        u += base;\n"
        "        return p.alignCorners != 0u ? (u + 1.0f) * 0.5f * float(len - 1u) : ((u + 1.0f) * float(len) - 1.0f) * 0.5f;\n"
        "    }\n"
        "    if (p.relativeCoordinates != 0u) {\n"
        "        base = p.alignCorners != 0u ? (outLen > 1u ? float(index) * float(len - 1u) / float(outLen - 1u) : 0.0f)\n"
        "                                    : (float(index) + 0.5f) * float(len) / float(outLen) - 0.5f;\n"
        "    }\n"
        "    return u + base;\n"
        "}\n\n"
        "kernel void mpsgraph_sample(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device const %s *grid [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint ow = gid %% p.outWidth;\n"
        "    uint rest = gid / p.outWidth;\n"
        "    uint oh = rest %% p.outHeight;\n"
        "    rest /= p.outHeight;\n"
        "    uint c = rest %% p.channels;\n"
        "    uint n = rest / p.channels;\n"
        "    uint at = ((n * p.outHeight + oh) * p.outWidth + ow) * 2u;\n"
        "    float px = mpsgraph_pixel(float(grid[at]), ow, p.inWidth, p.outWidth, p);\n"
        "    float py = mpsgraph_pixel(float(grid[at + 1u]), oh, p.inHeight, p.outHeight, p);\n"
        "    int xs[2], ys[2];\n"
        "    float fx = 0.0f, fy = 0.0f;\n"
        "    if (p.bilinear != 0u) {\n"
        "        xs[0] = int(floor(px)); xs[1] = xs[0] + 1; fx = px - floor(px);\n"
        "        ys[0] = int(floor(py)); ys[1] = ys[0] + 1; fy = py - floor(py);\n"
        "    } else {\n"
        "        float lx = floor(px), ly = floor(py);\n"
        "        bool ux, uy;\n"
        "        if (p.rounding == 2u) { ux = px > lx; uy = py > ly; }\n"
        "        else if (p.rounding == 3u) { ux = false; uy = false; }\n"
        "        else if (p.rounding == 1u) { ux = px - lx > 0.5f; uy = py - ly > 0.5f; }\n"
        "        else { ux = px - lx >= 0.5f; uy = py - ly >= 0.5f; }\n"
        "        xs[0] = int(lx) + (ux ? 1 : 0); xs[1] = xs[0];\n"
        "        ys[0] = int(ly) + (uy ? 1 : 0); ys[1] = ys[0];\n"
        "    }\n"
        "    float acc = 0.0f;\n"
        "    for (int dy = 0; dy < 2; dy++) {\n"
        "        for (int dx = 0; dx < 2; dx++) {\n"
        "            float w = (dx == 0 ? 1.0f - fx : fx) * (dy == 0 ? 1.0f - fy : fy);\n"
        "            if (w == 0.0f) continue;\n"
        "            float sign = 1.0f;\n"
        "            int ix = mpsgraph_boundary(xs[dx], int(p.inWidth), p.paddingMode, &sign);\n"
        "            int iy = mpsgraph_boundary(ys[dy], int(p.inHeight), p.paddingMode, &sign);\n"
        "            float v = p.paddingMode == 4u ? 0.0f : p.constantValue;\n"
        "            if (ix >= 0 && iy >= 0)\n"
        "                v = sign * float(in[n * p.xStride[0] + c * p.xStride[1] + uint(iy) * p.xStride[2] + uint(ix) * p.xStride[3]]);\n"
        "            acc += w * v;\n"
        "        }\n"
        "    }\n"
        "    out[n * p.yStride[0] + c * p.yStride[1] + oh * p.yStride[2] + ow * p.yStride[3]] = %s(acc);\n"
        "}\n",
        storage, coordinates, storage, storage);
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLStencil(uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    if (storage == NULL || MPSGraphTypeClassOf(type) != MPSGraphTypeClassFloat)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendBoundary(&t);
    // MPSGraphReductionMode: 0 min, 1 max, 2 sum, 3 product, 4 argmin, 5 argmax
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint batch;\n"
        "    uint reduction;\n"
        "    uint boundary;\n"
        "    float constantValue;\n"
        "    uint inShape[4];\n"
        "    uint outShape[4];\n"
        "    uint weightShape[4];\n"
        "    uint stride[4];\n"
        "    uint dilation[4];\n"
        "    int start[4];\n"
        "};\n\n"
        "kernel void mpsgraph_stencil(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device const %s *weights [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rest = gid;\n"
        "    int pos[4];\n"
        "    for (uint k = 4; k > 0; k--) { pos[k - 1] = int(rest %% p.outShape[k - 1]); rest /= p.outShape[k - 1]; }\n"
        "    uint inBase = rest * p.inShape[0] * p.inShape[1] * p.inShape[2] * p.inShape[3];\n"
        "    uint taps = p.weightShape[0] * p.weightShape[1] * p.weightShape[2] * p.weightShape[3];\n"
        "    float acc = p.reduction == 3u ? 1.0f : 0.0f;\n"
        "    uint best = 0;\n"
        "    for (uint tap = 0; tap < taps; tap++) {\n"
        "        uint tr = tap;\n"
        "        uint at = 0;\n"
        "        uint mul = 1;\n"
        "        float sign = 1.0f;\n"
        "        bool outside = false;\n"
        "        for (uint k = 4; k > 0; k--) {\n"
        "            uint d = k - 1;\n"
        "            uint kc = tr %% p.weightShape[d];\n"
        "            tr /= p.weightShape[d];\n"
        "            int q = p.start[d] + pos[d] * int(p.stride[d]) + int(kc * p.dilation[d]);\n"
        "            q = mpsgraph_boundary(q, int(p.inShape[d]), p.boundary, &sign);\n"
        "            if (q < 0) { outside = true; } else { at += uint(q) * mul; }\n"
        "            mul *= p.inShape[d];\n"
        "        }\n"
        "        float x = outside ? (p.boundary == 4u ? 0.0f : p.constantValue) : sign * float(in[inBase + at]);\n"
        "        float v = x * float(weights[tap]);\n"
        "        if (p.reduction == 2u) acc += v;\n"
        "        else if (p.reduction == 3u) acc *= v;\n"
        "        else if (tap == 0 || ((p.reduction == 0u || p.reduction == 4u) ? v < acc : v > acc)) { acc = v; best = tap; }\n"
        "    }\n"
        "    out[gid] = %s(p.reduction >= 4u ? float(best) : acc);\n"
        "}\n",
        storage, storage, storage, storage);
    return MPSGraphMSLFinish(&t);
}

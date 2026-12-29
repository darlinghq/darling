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

#include "MPSGraphImToColMSL.h"
#include "MPSGraphMSLInternal.h"

// QUIRK: the columns are a tensor [N, C*KH*KW, OH*OW], channel first within a column and the blocks in row-major order,
// for NCHW and NHWC images alike. The public contract leaves the layout open. Observed on macOS 27.3, arm64 (tier 2).
// Test: mpsgraph_imtocol.
static const struct { unsigned axis, dimension; } columnLayout[] = {
    { MPSGraphColumnBatch, 0 },
    { MPSGraphColumnChannel, 1 },
    { MPSGraphColumnKernelY, 1 },
    { MPSGraphColumnKernelX, 1 },
    { MPSGraphColumnBlockY, 2 },
    { MPSGraphColumnBlockX, 2 },
};

enum { Tile = 8, MaxThreads = 4 * 1024 * 1024 };

int MPSGraphColumnLayout(const int64_t *sizes, int64_t shape[3], uint32_t *strides)
{
    for (unsigned d = 0; d < 3; d++)
        shape[d] = 1;
    uint64_t stride = 1;
    for (unsigned i = MPSGraphColumnAxisCount; i > 0; i--) {
        unsigned axis = columnLayout[i - 1].axis;
        int64_t *dim = &shape[columnLayout[i - 1].dimension];
        int64_t size = sizes[axis];
        if (size == 0)
            *dim = 0;
        else if (*dim != 0 && (size < 0 || *dim < 0))
            *dim = -1;
        else if (__builtin_mul_overflow(*dim, size, dim))
            return 0;
        if (strides != NULL) {
            if (size < 0 || stride > UINT32_MAX)
                return 0;
            strides[axis] = (uint32_t)stride;
            stride *= (uint64_t)size;
        }
    }
    return 1;
}

int MPSGraphColumnResolve(int64_t *sizes, const int64_t shape[3])
{
    for (unsigned d = 0; d < 3; d++) {
        if (shape[d] < 0)
            continue;
        int64_t known = 1;
        unsigned unknown = 0, missing = 0;
        for (unsigned i = 0; i < MPSGraphColumnAxisCount; i++) {
            if (columnLayout[i].dimension != d)
                continue;
            unsigned axis = columnLayout[i].axis;
            if (sizes[axis] < 0) {
                unknown++;
                missing = axis;
            } else if (__builtin_mul_overflow(known, sizes[axis], &known)) {
                return 0;
            }
        }
        if (unknown == 1 && known != 0) {
            if (shape[d] % known != 0)
                return 0;
            sizes[missing] = shape[d] / known;
        }
    }
    return 1;
}

uint32_t MPSGraphImToColThreads(int fold, MPSGraphImToColParams *p)
{
    uint32_t jobs = p->count;
    if (!fold && jobs != 0) {
        uint32_t inner = p->columnSize[columnLayout[MPSGraphColumnAxisCount - 1].axis];
        jobs = (jobs / inner) * ((inner + Tile - 1) / Tile);
    }
    // A grid-stride loop keeps the dispatch within the Vulkan workgroup count limit.
    p->threads = jobs < MaxThreads ? jobs : MaxThreads;
    return p->threads;
}

static void appendUnfold(MPSGraphMSLText *t, int wordCopy)
{
    static const char *names[] = { "n", "c", "ky", "kx", "by", "bx" };
    unsigned inner = columnLayout[MPSGraphColumnAxisCount - 1].axis;
    MPSGraphMSLAppend(t,
        "    uint inner = p.columnSize[%u];\n"
        "    uint tiles = (inner + %uu - 1u) / %uu;\n"
        "    uint jobs = (p.count / inner) * tiles;\n"
        "    for (uint job = gid; job < jobs; job += p.threads) {\n"
        "        uint rem = job / tiles;\n"
        "        uint first = (job %% tiles) * %uu;\n"
        "        uint base = rem * inner;\n",
        inner, Tile, Tile, Tile);
    for (unsigned i = MPSGraphColumnAxisCount - 1; i > 0; i--) {
        unsigned axis = columnLayout[i - 1].axis;
        if (i == 1)
            MPSGraphMSLAppend(t, "        uint %s = rem;\n", names[axis]);
        else
            MPSGraphMSLAppend(t, "        uint %s = rem %% p.columnSize[%u];\n"
                                 "        rem /= p.columnSize[%u];\n", names[axis], axis, axis);
    }
    // The full tile is contiguous in both buffers when a unit step advances through an NCHW row.
    if (wordCopy && inner == MPSGraphColumnBlockX) {
        MPSGraphMSLAppend(t,
            "        uint y = by * p.strideY + ky * p.dilationY - p.padTop;\n"
            "        uint x = first * p.strideX + kx * p.dilationX - p.padLeft;\n"
            "        if (p.channelsLast == 0u && p.strideX == 1u && inner - first >= %uu\n"
            "            && y < p.imageHeight && x < p.imageWidth && p.imageWidth - x >= %uu) {\n"
            "            uint start = imageIndex(p, n, c, y, x);\n"
            "            device const packed_uint4 *src = (device const packed_uint4 *)(in + start);\n"
            "            device packed_uint4 *dst = (device packed_uint4 *)(out + base + first);\n",
            Tile, Tile);
        for (unsigned i = 0; i < Tile / 4; i++)
            MPSGraphMSLAppend(t, "            dst[%u] = src[%u];\n", i, i);
        MPSGraphMSLAppend(t, "            continue;\n        }\n");
    }
    MPSGraphMSLAppend(t,
        "        uint end = min(first + %uu, inner);\n"
        "        for (uint %s = first; %s < end; %s++) {\n"
        "            uint y = by * p.strideY + ky * p.dilationY - p.padTop;\n"
        "            uint x = bx * p.strideX + kx * p.dilationX - p.padLeft;\n"
        "            out[base + %s] = y < p.imageHeight && x < p.imageWidth\n"
        "                ? in[imageIndex(p, n, c, y, x)] : Storage(0);\n"
        "        }\n"
        "    }\n", Tile, names[inner], names[inner], names[inner], names[inner]);
}

static void appendHalfConversion(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t,
        "static inline float loadHalf(uint bits) {\n"
        "    uint sign = (bits & 0x8000u) << 16u;\n"
        "    uint exp = (bits >> 10u) & 31u;\n"
        "    uint fraction = bits & 1023u;\n"
        "    if (exp == 0u) {\n"
        "        uint magnitude = as_type<uint>(float(fraction) * 5.9604644775390625e-8f);\n"
        "        return as_type<float>(sign | magnitude);\n"
        "    }\n"
        "    uint bias = exp == 31u ? 255u : exp + 112u;\n"
        "    return as_type<float>(sign | (bias << 23u) | (fraction << 13u));\n"
        "}\n"
        "static inline uint storeHalf(float value) {\n"
        "    uint bits = as_type<uint>(value);\n"
        "    uint sign = (bits >> 16u) & 0x8000u;\n"
        "    uint mag = bits & 0x7fffffffu;\n"
        "    if (mag > 0x7f800000u) return sign | 0x7e00u;\n"
        "    if (mag >= 0x477ff000u) return sign | 0x7c00u;\n"
        "    if (mag >= 0x38800000u) {\n"
        "        uint normal = mag - 0x38000000u;\n"
        "        return sign | ((normal + 0xfffu + ((normal >> 13u) & 1u)) >> 13u);\n"
        "    }\n"
        "    if (mag < 0x33000000u) return sign;\n"
        "    uint shift = 126u - (mag >> 23u);\n"
        "    uint fraction = (mag & 0x7fffffu) | 0x800000u;\n"
        "    uint bias = (1u << (shift - 1u)) - 1u + ((fraction >> shift) & 1u);\n"
        "    return sign | ((fraction + bias) >> shift);\n"
        "}\n");
}

static void appendNarrowSum(MPSGraphMSLText *t, uint32_t type, const char *compute)
{
    // Access the packed representation with byte loads to avoid optional 16-bit shader types.
    if (type == MPSGraphDTComplexFloat16) {
        appendHalfConversion(t);
        MPSGraphMSLAppend(t,
            "static inline float2 decodeSum(Storage bits) {\n"
            "    return float2(loadHalf(bits & 0xffffu), loadHalf(bits >> 16u));\n"
            "}\n"
            "static inline Storage encodeSum(float2 value) {\n"
            "    return storeHalf(value.x) | (storeHalf(value.y) << 16u);\n"
            "}\n");
        return;
    }
    if (type == MPSGraphDTFloat16)
        appendHalfConversion(t);
    const char *decode = "bits";
    const char *encode = "value";
    if (type == MPSGraphDTFloat16) {
        decode = "loadHalf(bits)";
        encode = "storeHalf(value)";
    } else if (type == MPSGraphDTBFloat16) {
        decode = "as_type<float>(bits << 16u)";
        encode = "(word + 0x7fffu + ((word >> 16u) & 1u)) >> 16u";
    }
    MPSGraphMSLAppend(t,
        "static inline %s decodeSum(Storage value) {\n"
        "    uint bits = uint(value.x) | (uint(value.y) << 8u);\n"
        "    return %s;\n"
        "}\n"
        "static inline Storage encodeSum(%s value) {\n", compute, decode, compute);
    if (type == MPSGraphDTBFloat16) {
        MPSGraphMSLAppend(t,
            "    uint word = as_type<uint>(value);\n"
            "    if ((word & 0x7fffffffu) > 0x7f800000u) return Storage(uchar(0xc0u), uchar(word >> 24u));\n");
    }
    MPSGraphMSLAppend(t,
        "    uint bits = %s;\n"
        "    return Storage(uchar(bits), uchar(bits >> 8u));\n"
        "}\n", encode);
}

static void appendFoldPixel(MPSGraphMSLText *t, const char *compute, int boolean, int narrow)
{
    MPSGraphMSLAppend(t,
        "static inline Storage foldPixel(constant Params &p, device const Storage *in, uint index,\n"
        "                               uint strideY, uint strideX, uint dilationY, uint dilationX) {\n"
        "    uint lastY = (p.columnSize[%u] - 1u) * strideY;\n"
        "    uint lastX = (p.columnSize[%u] - 1u) * strideX;\n"
        "    uint rem = index;\n"
        "    uint c = 0u;\n"
        "    if (p.channelsLast != 0u) {\n"
        "        c = rem %% p.imageChannels;\n"
        "        rem /= p.imageChannels;\n"
        "    }\n"
        "    uint x = rem %% p.imageWidth + p.padLeft;\n"
        "    rem /= p.imageWidth;\n"
        "    uint y = rem %% p.imageHeight + p.padTop;\n"
        "    rem /= p.imageHeight;\n"
        "    if (p.channelsLast == 0u) {\n"
        "        c = rem %% p.imageChannels;\n"
        "        rem /= p.imageChannels;\n"
        "    }\n"
        // Each candidate tap must place its block origin in the valid window grid.
        "    uint loY = y > lastY ? 1u + (y - lastY - 1u) / dilationY : 0u;\n"
        "    uint loX = x > lastX ? 1u + (x - lastX - 1u) / dilationX : 0u;\n"
        "    uint hiY = min(y / dilationY + 1u, p.columnSize[%u]);\n"
        "    uint hiX = min(x / dilationX + 1u, p.columnSize[%u]);\n"
        "    uint base = rem * p.columnStride[%u] + c * p.columnStride[%u];\n"
        "    Storage first = Storage(0);\n"
        "    %s sum = %s(0);\n"
        "    uint hits = 0u;\n"
        "    for (uint iy = hiY; iy > loY; iy--) {\n"
        "        uint ky = iy - 1u;\n"
        "        uint oy = y - ky * dilationY;\n"
        "        if (oy %% strideY != 0u) continue;\n"
        "        uint row = base + ky * p.columnStride[%u] + (oy / strideY) * p.columnStride[%u];\n"
        "        for (uint ix = hiX; ix > loX; ix--) {\n"
        "            uint kx = ix - 1u;\n"
        "            uint ox = x - kx * dilationX;\n"
        "            if (ox %% strideX != 0u) continue;\n"
        "            Storage value = in[row + kx * p.columnStride[%u] + (ox / strideX) * p.columnStride[%u]];\n"
        "            if (hits == 0u) first = value;\n"
        "            %s%s(value);\n"
        "            hits++;\n"
        "        }\n"
        "    }\n"
        "    return hits < 2u ? first : %s(sum);\n"
        "}\n",
        MPSGraphColumnBlockY, MPSGraphColumnBlockX, MPSGraphColumnKernelY, MPSGraphColumnKernelX,
        MPSGraphColumnBatch, MPSGraphColumnChannel, compute, compute,
        MPSGraphColumnKernelY, MPSGraphColumnBlockY, MPSGraphColumnKernelX, MPSGraphColumnBlockX,
        boolean ? "sum = sum || " : "sum += ", narrow ? "decodeSum" : compute, narrow ? "encodeSum" : "Storage");
}

char *MPSGraphMSLImToCol(int fold, uint32_t type)
{
    const char *storage = MPSGraphMSLStorageType(type);
    const char *compute = MPSGraphMSLComputeType(type);
    if (storage == NULL)
        return NULL;
    size_t bytes = MPSGraphElementSize(type);
    int narrow = bytes == 2 || type == MPSGraphDTComplexFloat16;
    if (bytes == 2) {
        storage = "uchar2";
        if (type == MPSGraphDTInt16 || type == MPSGraphDTUInt16)
            compute = "uint";
    } else if (type == MPSGraphDTComplexFloat16) {
        storage = "uint";
        compute = "float2";
    } else if (!fold || MPSGraphTypeClassOf(type) == MPSGraphTypeClassSigned) {
        // Copy float bit patterns directly, and use unsigned arithmetic for wrapping integer sums.
        static const char *const bits[] = { NULL, "uchar", NULL, NULL, "uint", NULL, NULL, NULL, "ulong" };
        storage = type == MPSGraphDTComplexFloat32 ? "uint2" : bits[bytes];
        compute = bytes == 8 ? "ulong" : "uint";
    } else if (type == MPSGraphDTComplexFloat32) {
        compute = "float2";
    } else if (type == MPSGraphDTUInt8) {
        compute = "uint";
    }

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s Storage;\n"
        "struct Params {\n"
        "    uint count, threads;\n"
        "    uint columnSize[%u];\n"
        "    uint columnStride[%u];\n"
        "    uint imageHeight, imageWidth, imageChannels, channelsLast;\n"
        "    uint strideY, strideX, dilationY, dilationX, padTop, padLeft;\n"
        "};\n"
        "static inline uint imageIndex(constant Params &p, uint n, uint c, uint y, uint x) {\n"
        "    if (p.channelsLast != 0u) return ((n * p.imageHeight + y) * p.imageWidth + x) * p.imageChannels + c;\n"
        "    return ((n * p.imageChannels + c) * p.imageHeight + y) * p.imageWidth + x;\n"
        "}\n", storage, MPSGraphColumnAxisCount, MPSGraphColumnAxisCount);
    if (fold) {
        if (narrow)
            appendNarrowSum(&t, type, compute);
        appendFoldPixel(&t, compute, type == MPSGraphDTBool, narrow);
    }
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_columns(device const Storage *in [[buffer(0)]],\n"
        "    device Storage *out [[buffer(1)]], constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]]) {\n"
        "    if (gid >= p.threads) return;\n");
    if (fold) {
        // Literal steps let the compiler remove divisions from the common overlapping case.
        MPSGraphMSLAppend(&t,
            "    bool unitSteps = p.strideY == 1u && p.strideX == 1u && p.dilationY == 1u && p.dilationX == 1u;\n"
            "    for (uint index = gid; index < p.count; index += p.threads) {\n"
            "        if (unitSteps) out[index] = foldPixel(p, in, index, 1u, 1u, 1u, 1u);\n"
            "        else out[index] = foldPixel(p, in, index, p.strideY, p.strideX, p.dilationY, p.dilationX);\n"
            "    }\n");
    } else {
        appendUnfold(&t, MPSGraphElementSize(type) == 4);
    }
    MPSGraphMSLAppend(&t, "}\n");
    return MPSGraphMSLFinish(&t);
}

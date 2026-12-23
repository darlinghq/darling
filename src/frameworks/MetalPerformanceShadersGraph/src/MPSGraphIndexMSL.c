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

// MSL for gather, scatter, sort, topK, cumulative, bandPart, oneHot and matrix inverse.

#include "MPSGraphIndexMSL.h"
#include "MPSGraphMSLInternal.h"

#include <stdlib.h>
#include <string.h>

// The unsigned type elements of a given size are moved as.
static const char *rawType(size_t size)
{
    switch (size) {
        case 1: return "uchar";
        case 2: return "ushort";
        case 4: return "uint";
        case 8: return "ulong";
        default: return NULL;
    }
}

static int isIndexType(uint32_t type)
{
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(type);
    return cls == MPSGraphTypeClassSigned || cls == MPSGraphTypeClassUnsigned;
}

char *MPSGraphMSLGather(MPSGraphGatherKind kind, size_t elementSize, uint32_t indexType)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL || !isIndexType(indexType))
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count; uint inner; uint indexCount; uint length; uint outerPerBatch; uint depth;\n"
        "    uint dims[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_gather(\n"
        "    device const %s *src [[buffer(0)]],\n"
        "    device const %s *idx [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint j = gid %% p.inner;\n"
        "    uint t = gid / p.inner;\n",
        MPSGRAPH_MAX_RANK, raw, MPSGraphMSLStorageType(indexType), raw);
    if (kind == MPSGraphGatherAxis) {
        MPSGraphMSLAppend(&t,
            "    uint i = t %% p.indexCount;\n"
            "    uint o = t / p.indexCount;\n"
            "    uint batch = o / p.outerPerBatch;\n"
            "    long v = long(idx[batch * p.indexCount + i]);\n"
            "    if (v < 0 || v >= long(p.length)) { out[gid] = 0; return; }\n"
            "    out[gid] = src[(o * p.length + uint(v)) * p.inner + j];\n");
    } else if (kind == MPSGraphGatherAlongAxis) {
        MPSGraphMSLAppend(&t,
            "    uint o = t / p.indexCount;\n"
            "    long v = long(idx[gid]);\n"
            "    if (v < 0 || v >= long(p.length)) { out[gid] = 0; return; }\n"
            "    out[gid] = src[(o * p.length + uint(v)) * p.inner + j];\n");
    } else {
        MPSGraphMSLAppend(&t,
            "    uint batch = t / p.indexCount;\n"
            "    uint offset = 0;\n"
            "    for (uint k = 0; k < p.depth; k++) {\n"
            "        long v = long(idx[t * p.depth + k]);\n"
            "        if (v < 0 || v >= long(p.dims[k])) { out[gid] = 0; return; }\n"
            "        offset = offset * p.dims[k] + uint(v);\n"
            "    }\n"
            "    out[gid] = src[(batch * p.length + offset) * p.inner + j];\n");
    }
    MPSGraphMSLAppend(&t, "}\n");
    return MPSGraphMSLFinish(&t);
}

// ---- values a fold starts from ----

// The smallest (largest = 0) or largest finite value of a type, as an MSL expression of its
// compute type.
static const char *extremeLiteral(uint32_t type, int largest)
{
    switch (type) {
        case MPSGraphDTFloat32: return largest ? "3.402823466e+38f" : "-3.402823466e+38f";
        case MPSGraphDTFloat16: return largest ? "65504.0f" : "-65504.0f";
        case MPSGraphDTBFloat16: return largest ? "3.3895314e+38f" : "-3.3895314e+38f";
        case MPSGraphDTInt8: return largest ? "127" : "-128";
        case MPSGraphDTInt16: return largest ? "32767" : "-32768";
        case MPSGraphDTInt32: return largest ? "2147483647" : "(-2147483647 - 1)";
        case MPSGraphDTInt64: return largest ? "9223372036854775807L" : "(-9223372036854775807L - 1L)";
        case MPSGraphDTUInt8: return largest ? "255" : "0";
        case MPSGraphDTUInt16: return largest ? "65535" : "0";
        case MPSGraphDTUInt32: return largest ? "4294967295u" : "0u";
        case MPSGraphDTUInt64: return largest ? "18446744073709551615UL" : "0UL";
        default: return NULL;
    }
}

static const char *scatterIdentity(uint32_t type, unsigned mode)
{
    switch (mode) {
        case MPSGraphScatterMul:
        case MPSGraphScatterDiv: return "1";
        case MPSGraphScatterMin: return extremeLiteral(type, 1);
        case MPSGraphScatterMax: return extremeLiteral(type, 0);
        default: return "0";
    }
}

char *MPSGraphMSLScatter(int nd, uint32_t dataType, unsigned mode, uint32_t indexType)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(dataType);
    if (storage == NULL || !isIndexType(indexType) || mode >= MPSGraphScatterModeCount ||
        (cls == MPSGraphTypeClassBool && mode != MPSGraphScatterSet))
        return NULL;
    int isFloat = cls == MPSGraphTypeClassFloat;
    const char *expr = NULL;
    switch (mode) {
        case MPSGraphScatterAdd: expr = "a + u"; break;
        case MPSGraphScatterSub: expr = "a - u"; break;
        case MPSGraphScatterMul: expr = "a * u"; break;
        case MPSGraphScatterDiv: expr = isFloat ? "a / u" : "u == CT(0) ? CT(0) : a / u"; break;
        case MPSGraphScatterMin: expr = isFloat ? "fmin(a, u)" : "min(a, u)"; break;
        case MPSGraphScatterMax: expr = isFloat ? "fmax(a, u)" : "max(a, u)"; break;
        default: expr = "u"; break;
    }
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s CT;\n\n"
        "struct Params {\n"
        "    uint count; uint inner; uint updateCount; uint tuplesPerBatch; uint regionCount;\n"
        "    uint length; uint depth; uint perElement; uint mark;\n"
        "    uint dims[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_scatter_%s(\n"
        "    device %s *out [[buffer(0)]],\n"
        "    device const %s *up [[buffer(1)]],\n"
        "    device const %s *idx [[buffer(2)]],\n"
        "    device uchar *touched [[buffer(3)]],\n"
        "    constant Params &p [[buffer(4)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n",
        MPSGraphMSLComputeType(dataType), MPSGRAPH_MAX_RANK, nd ? "nd" : "axis", storage, storage,
        MPSGraphMSLStorageType(indexType));
    if (nd) {
        MPSGraphMSLAppend(&t,
            "    uint j = gid;\n"
            "    for (uint n = 0; n < p.updateCount; n++) {\n"
            "        uint batch = n / p.tuplesPerBatch;\n"
            "        uint offset = 0;\n"
            "        bool valid = true;\n"
            "        for (uint k = 0; k < p.depth; k++) {\n"
            "            long v = long(idx[n * p.depth + k]);\n"
            "            if (v < 0 || v >= long(p.dims[k])) { valid = false; break; }\n"
            "            offset = offset * p.dims[k] + uint(v);\n"
            "        }\n"
            "        if (!valid) continue;\n"
            "        uint s = n * p.inner + j;\n"
            "        uint d = (batch * p.regionCount + offset) * p.inner + j;\n");
    } else {
        MPSGraphMSLAppend(&t,
            "    uint j = gid %% p.inner;\n"
            "    uint o = gid / p.inner;\n"
            "    for (uint n = 0; n < p.updateCount; n++) {\n"
            "        uint s = (o * p.updateCount + n) * p.inner + j;\n"
            "        long v = long(idx[p.perElement != 0 ? s : n]);\n"
            "        if (v < 0 || v >= long(p.length)) continue;\n"
            "        uint d = (o * p.length + uint(v)) * p.inner + j;\n");
    }
    MPSGraphMSLAppend(&t,
        "        CT a = CT(out[d]);\n"
        "        CT u = CT(up[s]);\n"
        "        (void)a;\n"
        "        out[d] = ");
    MPSGraphMSLAppendStore(&t, dataType, expr);
    MPSGraphMSLAppend(&t,
        ";\n"
        "        if (p.mark != 0) touched[d] = 1;\n"
        "    }\n"
        "}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLScatterFill(uint32_t dataType, unsigned mode)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    const char *identity = scatterIdentity(dataType, mode);
    if (storage == NULL || identity == NULL)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_fill(\n"
        "    device %s *out [[buffer(0)]],\n"
        "    constant uint &count [[buffer(1)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= count) return;\n"
        "    out[gid] = ",
        storage);
    MPSGraphMSLAppendStore(&t, dataType, identity);
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLScatterUntouched(size_t elementSize)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_untouched(\n"
        "    device %s *out [[buffer(0)]],\n"
        "    device const uchar *touched [[buffer(1)]],\n"
        "    constant uint &count [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid < count && touched[gid] == 0) out[gid] = 0;\n"
        "}\n",
        raw);
    return MPSGraphMSLFinish(&t);
}

// ---- sort ----

static void appendSortParams(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t,
        "struct Params {\n"
        "    uint count; uint length; uint inner; uint width; uint descending; uint outLength; uint indices;\n"
        "};\n\n");
}

char *MPSGraphMSLSort(uint32_t dataType)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(dataType);
    if (storage == NULL)
        return NULL;
    const char *computeType = cls == MPSGraphTypeClassBool ? "int" : MPSGraphMSLComputeType(dataType);
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t, "typedef %s CT;\n\n", computeType);
    appendSortParams(&t);
    MPSGraphMSLAppend(&t,
        "// whether x sorts strictly before y\n"
        "static inline bool before(CT x, CT y, uint descending) {\n");
    if (cls == MPSGraphTypeClassFloat) {
        MPSGraphMSLAppend(&t,
            "    if (descending != 0) { CT s = x; x = y; y = s; }\n"
            "    if (isnan(x)) return false;\n"
            "    if (isnan(y)) return true;\n"
            "    return x < y;\n");
    } else {
        MPSGraphMSLAppend(&t, "    return descending != 0 ? y < x : x < y;\n");
    }
    MPSGraphMSLAppend(&t,
        "}\n\n"
        "kernel void mpsgraph_sort(\n"
        "    device const %s *values [[buffer(0)]],\n"
        "    device const uint *from [[buffer(1)]],\n"
        "    device uint *to [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint j = gid %% p.inner;\n"
        "    uint t = gid / p.inner;\n"
        "    uint k = t %% p.length;\n"
        "    uint base = (t / p.length) * p.length * p.inner + j;\n"
        "    if (p.width == 0) { to[gid] = k; return; }\n"
        "    uint start = k - k %% (2 * p.width);\n"
        "    uint aLength = min(p.width, p.length - start);\n"
        "    uint b0 = start + aLength;\n"
        "    uint bLength = min(p.width, p.length - b0);\n"
        "    uint d = k - start;\n"
        "    uint lo = d > bLength ? d - bLength : 0;\n"
        "    uint hi = min(d, aLength);\n"
        "    while (lo < hi) {\n"
        "        uint mid = (lo + hi) / 2;\n"
        "        uint x = from[base + (start + mid) * p.inner];\n"
        "        uint y = from[base + (b0 + d - 1 - mid) * p.inner];\n"
        "        if (!before(CT(values[base + y * p.inner]), CT(values[base + x * p.inner]), p.descending)) lo = mid + 1;\n"
        "        else hi = mid;\n"
        "    }\n"
        "    uint a = lo;\n"
        "    uint b = d - lo;\n"
        "    uint result;\n"
        "    if (a < aLength) {\n"
        "        result = from[base + (start + a) * p.inner];\n"
        "        if (b < bLength) {\n"
        "            uint other = from[base + (b0 + b) * p.inner];\n"
        "            if (before(CT(values[base + other * p.inner]), CT(values[base + result * p.inner]), p.descending))\n"
        "                result = other;\n"
        "        }\n"
        "    } else {\n"
        "        result = from[base + (b0 + b) * p.inner];\n"
        "    }\n"
        "    to[gid] = result;\n"
        "}\n",
        storage);
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLSortTake(size_t elementSize)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendSortParams(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_sort_take(\n"
        "    device const %s *values [[buffer(0)]],\n"
        "    device const uint *order [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint j = gid %% p.inner;\n"
        "    uint t = gid / p.inner;\n"
        "    uint k = t %% p.outLength;\n"
        "    uint o = t / p.outLength;\n"
        "    uint position = order[(o * p.length + k) * p.inner + j];\n"
        "    if (p.indices != 0) { ((device uint *)out)[gid] = position; return; }\n"
        "    out[gid] = values[(o * p.length + position) * p.inner + j];\n"
        "}\n",
        raw, raw);
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLTopKGradient(size_t elementSize)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    appendSortParams(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_topk_gradient(\n"
        "    device const %s *gradient [[buffer(0)]],\n"
        "    device const uint *order [[buffer(1)]],\n"
        "    device %s *out [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint j = gid %% p.inner;\n"
        "    uint o = gid / p.inner;\n"
        "    for (uint k = 0; k < p.length; k++) out[(o * p.length + k) * p.inner + j] = 0;\n"
        "    for (uint r = 0; r < p.outLength; r++) {\n"
        "        uint position = order[(o * p.length + r) * p.inner + j];\n"
        "        out[(o * p.length + position) * p.inner + j] = gradient[(o * p.outLength + r) * p.inner + j];\n"
        "    }\n"
        "}\n",
        raw, raw);
    return MPSGraphMSLFinish(&t);
}

// ---- cumulative ----

char *MPSGraphMSLCumulative(unsigned op, uint32_t dataType)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(dataType);
    if (storage == NULL || cls == MPSGraphTypeClassBool || op >= MPSGraphCumulativeCount)
        return NULL;
    int isFloat = cls == MPSGraphTypeClassFloat;
    const char *combine, *identity;
    switch (op) {
        case MPSGraphCumulativeSum: combine = "acc + v"; identity = "0"; break;
        case MPSGraphCumulativeProduct: combine = "acc * v"; identity = "1"; break;
        case MPSGraphCumulativeMin:
            combine = isFloat ? "fmin(acc, v)" : "min(acc, v)";
            identity = extremeLiteral(dataType, 1);
            break;
        default:
            combine = isFloat ? "fmax(acc, v)" : "max(acc, v)";
            identity = extremeLiteral(dataType, 0);
            break;
    }
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s CT;\n\n"
        "struct Params { uint count; uint length; uint inner; uint exclusive; uint reverse; };\n\n"
        "kernel void mpsgraph_cumulative(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint base = (gid / p.inner) * p.length * p.inner + gid %% p.inner;\n"
        "    CT acc = CT(%s);\n"
        "    for (uint k = 0; k < p.length; k++) {\n"
        "        uint at = base + (p.reverse != 0 ? p.length - 1 - k : k) * p.inner;\n"
        "        CT v = CT(in[at]);\n"
        "        CT previous = acc;\n"
        "        acc = k == 0 ? v : CT(%s);\n"
        "        out[at] = p.exclusive != 0 ? ",
        MPSGraphMSLComputeType(dataType), storage, storage, identity, combine);
    MPSGraphMSLAppendStore(&t, dataType, "previous");
    MPSGraphMSLAppend(&t, " : ");
    MPSGraphMSLAppendStore(&t, dataType, "acc");
    MPSGraphMSLAppend(&t, ";\n    }\n}\n");
    return MPSGraphMSLFinish(&t);
}

// ---- bandPart ----

char *MPSGraphMSLBand(size_t elementSize, uint32_t boundType)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL || !isIndexType(boundType))
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params { uint count; uint rows; uint columns; };\n\n"
        "kernel void mpsgraph_band(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device const %s *lower [[buffer(1)]],\n"
        "    device const %s *upper [[buffer(2)]],\n"
        "    device %s *out [[buffer(3)]],\n"
        "    constant Params &p [[buffer(4)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    long i = long((gid / p.columns) %% p.rows);\n"
        "    long j = long(gid %% p.columns);\n"
        "    long l = long(lower[0]);\n"
        "    long u = long(upper[0]);\n"
        "    out[gid] = (l < 0 || i - j <= l) && (u < 0 || j - i <= u) ? in[gid] : %s(0);\n"
        "}\n",
        raw, MPSGraphMSLStorageType(boundType), MPSGraphMSLStorageType(boundType), raw, raw);
    return MPSGraphMSLFinish(&t);
}

// ---- oneHot ----

char *MPSGraphMSLOneHot(size_t elementSize, uint32_t indexType)
{
    const char *raw = rawType(elementSize);
    if (raw == NULL || !isIndexType(indexType))
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params { uint count; uint depth; uint inner; };\n\n"
        "kernel void mpsgraph_onehot(\n"
        "    device const %s *idx [[buffer(0)]],\n"
        "    device const %s *on [[buffer(1)]],\n"
        "    device const %s *off [[buffer(2)]],\n"
        "    device %s *out [[buffer(3)]],\n"
        "    constant Params &p [[buffer(4)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint j = gid %% p.inner;\n"
        "    uint t = gid / p.inner;\n"
        "    uint c = t %% p.depth;\n"
        "    uint o = t / p.depth;\n"
        "    out[gid] = long(idx[o * p.inner + j]) == long(c) ? on[0] : off[0];\n"
        "}\n",
        MPSGraphMSLStorageType(indexType), raw, raw, raw);
    return MPSGraphMSLFinish(&t);
}

// ---- matrix inverse ----

char *MPSGraphMSLInverse(uint32_t dataType)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    if (storage == NULL || MPSGraphTypeClassOf(dataType) != MPSGraphTypeClassFloat)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params { uint count; uint n; };\n\n"
        "kernel void mpsgraph_inverse(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    device float *scratch [[buffer(2)]],\n"
        "    constant Params &p [[buffer(3)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint n = p.n;\n"
        "    uint w = 2 * n;\n"
        "    device float *a = scratch + gid * n * w;\n"
        "    for (uint r = 0; r < n; r++) {\n"
        "        for (uint c = 0; c < n; c++) {\n"
        "            a[r * w + c] = float(in[gid * n * n + r * n + c]);\n"
        "            a[r * w + n + c] = r == c ? 1.0f : 0.0f;\n"
        "        }\n"
        "    }\n"
        "    for (uint col = 0; col < n; col++) {\n"
        "        uint pivot = col;\n"
        "        for (uint r = col + 1; r < n; r++)\n"
        "            if (fabs(a[r * w + col]) > fabs(a[pivot * w + col])) pivot = r;\n"
        "        if (pivot != col) {\n"
        "            for (uint c = 0; c < w; c++) {\n"
        "                float s = a[col * w + c];\n"
        "                a[col * w + c] = a[pivot * w + c];\n"
        "                a[pivot * w + c] = s;\n"
        "            }\n"
        "        }\n"
        "        float lead = a[col * w + col];\n"
        "        for (uint c = 0; c < w; c++) a[col * w + c] = a[col * w + c] / lead;\n"
        "        for (uint r = 0; r < n; r++) {\n"
        "            if (r == col) continue;\n"
        "            float f = a[r * w + col];\n"
        "            for (uint c = 0; c < w; c++) a[r * w + c] -= f * a[col * w + c];\n"
        "        }\n"
        "    }\n"
        "    for (uint r = 0; r < n; r++)\n"
        "        for (uint c = 0; c < n; c++)\n"
        "            out[gid * n * n + r * n + c] = %s(a[r * w + n + c]);\n"
        "}\n",
        storage, storage, storage);
    return MPSGraphMSLFinish(&t);
}

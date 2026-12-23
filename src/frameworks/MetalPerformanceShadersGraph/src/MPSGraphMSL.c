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

#include "MPSGraphMSL.h"
#include "MPSGraphMSLInternal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MPSGraphTypeClass MPSGraphTypeClassOf(uint32_t dataType)
{
    switch (dataType) {
        case MPSGraphDTFloat32:
        case MPSGraphDTFloat16:
        case MPSGraphDTBFloat16:
            return MPSGraphTypeClassFloat;
        case MPSGraphDTInt8:
        case MPSGraphDTInt16:
        case MPSGraphDTInt32:
        case MPSGraphDTInt64:
            return MPSGraphTypeClassSigned;
        case MPSGraphDTUInt8:
        case MPSGraphDTUInt16:
        case MPSGraphDTUInt32:
        case MPSGraphDTUInt64:
            return MPSGraphTypeClassUnsigned;
        case MPSGraphDTBool:
            return MPSGraphTypeClassBool;
        default:
            return MPSGraphTypeClassUnsupported;
    }
}

const char *MPSGraphMSLStorageType(uint32_t dataType)
{
    switch (dataType) {
        case MPSGraphDTFloat32: return "float";
        case MPSGraphDTFloat16: return "half";
        case MPSGraphDTBFloat16: return "bfloat";
        case MPSGraphDTInt8: return "char";
        case MPSGraphDTInt16: return "short";
        case MPSGraphDTInt32: return "int";
        case MPSGraphDTInt64: return "long";
        case MPSGraphDTUInt8: return "uchar";
        case MPSGraphDTUInt16: return "ushort";
        case MPSGraphDTUInt32: return "uint";
        case MPSGraphDTUInt64: return "ulong";
        case MPSGraphDTBool: return "uchar";
        case MPSGraphDTComplexFloat32: return "float2";
        case MPSGraphDTComplexFloat16: return "half2";
        default: return NULL;
    }
}

const char *MPSGraphMSLComputeType(uint32_t dataType)
{
    switch (dataType) {
        case MPSGraphDTFloat32:
        case MPSGraphDTFloat16:
        case MPSGraphDTBFloat16:
            return "float";
        case MPSGraphDTInt8:
        case MPSGraphDTInt16:
        case MPSGraphDTInt32:
        case MPSGraphDTUInt8:
        case MPSGraphDTUInt16:
            return "int";
        case MPSGraphDTUInt32: return "uint";
        case MPSGraphDTInt64: return "long";
        case MPSGraphDTUInt64: return "ulong";
        case MPSGraphDTBool: return "bool";
        default: return NULL;
    }
}

size_t MPSGraphElementSize(uint32_t dataType)
{
    if (MPSGraphMSLStorageType(dataType) == NULL)
        return 0;
    size_t bits = dataType & 0xffff;
    return bits / 8;
}

// ---- string building ----

void MPSGraphMSLInit(MPSGraphMSLText *t)
{
    t->text = NULL;
    t->length = 0;
    t->capacity = 0;
    t->failed = 0;
}

void MPSGraphMSLAppend(MPSGraphMSLText *t, const char *format, ...)
{
    if (t->failed)
        return;
    for (;;) {
        size_t room = t->capacity - t->length;
        va_list args;
        va_start(args, format);
        int n = vsnprintf(t->text ? t->text + t->length : NULL, room, format, args);
        va_end(args);
        if (n < 0) {
            t->failed = 1;
            return;
        }
        if ((size_t)n < room) {
            t->length += (size_t)n;
            return;
        }
        size_t capacity = t->capacity ? t->capacity * 2 : 1024;
        while (capacity - t->length <= (size_t)n)
            capacity *= 2;
        char *grown = (char *)realloc(t->text, capacity);
        if (grown == NULL) {
            t->failed = 1;
            return;
        }
        t->text = grown;
        t->capacity = capacity;
    }
}

char *MPSGraphMSLFinish(MPSGraphMSLText *t)
{
    if (t->failed || t->text == NULL) {
        free(t->text);
        return NULL;
    }
    return t->text;
}

void MPSGraphMSLPrologue(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t, "#include <metal_stdlib>\nusing namespace metal;\n\n");
}

// Converts the stored element expression to the destination storage type; bool is stored as 0/1.
void MPSGraphMSLAppendStore(MPSGraphMSLText *t, uint32_t dstType, const char *value)
{
    if (dstType == MPSGraphDTBool)
        MPSGraphMSLAppend(t, "uchar(bool(%s) ? 1 : 0)", value);
    else
        MPSGraphMSLAppend(t, "%s(%s)", MPSGraphMSLStorageType(dstType), value);
}

// The loop that turns the thread index into coordinates and the index of each operand.
static void appendCoordinateLoop(MPSGraphMSLText *t, unsigned operands, const char *const *strideNames,
                                 const char *const *indexNames)
{
    MPSGraphMSLAppend(t, "    uint rem = gid;\n");
    for (unsigned i = 0; i < operands; i++)
        MPSGraphMSLAppend(t, "    uint %s = 0;\n", indexNames[i]);
    MPSGraphMSLAppend(t,
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.shape[d];\n"
        "        rem = rem / p.shape[d];\n");
    for (unsigned i = 0; i < operands; i++)
        MPSGraphMSLAppend(t, "        %s += co * p.%s[d];\n", indexNames[i], strideNames[i]);
    MPSGraphMSLAppend(t, "    }\n");
}

// ---- elementwise ----

static void appendFloatHelpers(MPSGraphMSLText *t)
{
    // erf from Abramowitz and Stegun, Handbook of Mathematical Functions, formula 7.1.26
    // (absolute error below 1.5e-7).
    MPSGraphMSLAppend(t,
        "static inline float mpsgraph_erf(float x) {\n"
        "    float ax = fabs(x);\n"
        "    float t = 1.0f / (1.0f + 0.3275911f * ax);\n"
        "    float poly = ((((1.061405429f * t - 1.453152027f) * t + 1.421413741f) * t - 0.284496736f) * t + 0.254829592f) * t;\n"
        "    float y = 1.0f - poly * exp(-ax * ax);\n"
        "    return x < 0.0f ? -y : y;\n"
        "}\n"
        // a negative base with an integral exponent has a real power
        "static inline float mpsgraph_pow(float a, float b) {\n"
        "    if (a < 0.0f && trunc(b) == b) {\n"
        "        float r = pow(-a, b);\n"
        "        return fmod(b, 2.0f) != 0.0f ? -r : r;\n"
        "    }\n"
        "    return pow(a, b);\n"
        "}\n\n");
}

static void appendIntegerHelpers(MPSGraphMSLText *t, int isSigned)
{
    MPSGraphMSLAppend(t,
        "static inline CT mpsgraph_ipow(CT a, CT b) {\n");
    if (isSigned) {
        MPSGraphMSLAppend(t,
            "    if (b < 0) {\n"
            "        if (a == CT(1)) return CT(1);\n"
            "        if (a == CT(-1)) return (b & CT(1)) != CT(0) ? CT(-1) : CT(1);\n"
            "        return CT(0);\n"
            "    }\n");
    }
    MPSGraphMSLAppend(t,
        "    CT r = CT(1);\n"
        "    while (b > CT(0)) {\n"
        "        if ((b & CT(1)) != CT(0)) r *= a;\n"
        "        a *= a;\n"
        "        b = b >> CT(1);\n"
        "    }\n"
        "    return r;\n"
        "}\n"
        "static inline CT mpsgraph_floormod(CT a, CT b) {\n"
        "    if (b == CT(0)) return a;\n");
    // QUIRK: floorModulo on integers is the truncated remainder (the sign follows the dividend),
    // not the floored one the documentation describes and floats use; a zero divisor gives the
    // dividend. Evidence: black-box observation on macOS 27.3 arm64 (tier 2), int8/16/32/64 and
    // uint32. Test: test_quirk_integer_floor_modulo_is_truncated.
    if (isSigned)
        MPSGraphMSLAppend(t, "    if (b == CT(-1)) return CT(0);\n"); // INT_MIN %% -1 is undefined
    MPSGraphMSLAppend(t,
        "    return a %% b;\n"
        "}\n\n");
}

const char *MPSGraphElementwiseExpression(const MPSGraphElementwiseOp *op, uint32_t typeSourceType)
{
    switch (MPSGraphTypeClassOf(typeSourceType)) {
        case MPSGraphTypeClassFloat: return op->floatExpr;
        case MPSGraphTypeClassSigned: return op->signedExpr;
        case MPSGraphTypeClassUnsigned: return op->unsignedExpr;
        case MPSGraphTypeClassBool: return op->boolExpr;
        default: return NULL;
    }
}

char *MPSGraphMSLElementwise(const MPSGraphElementwiseOp *op, const uint32_t *inputTypes, uint32_t outputType)
{
    static const char *const names[3] = { "a", "b", "c" };
    static const char *const strides[3] = { "stride0", "stride1", "stride2" };
    static const char *const indices[3] = { "i0", "i1", "i2" };

    if (op->arity < 1 || op->arity > 3 || op->typeSource >= op->arity)
        return NULL;
    uint32_t sourceType = inputTypes[op->typeSource];
    const char *expr = MPSGraphElementwiseExpression(op, sourceType);
    const char *computeType = MPSGraphMSLComputeType(sourceType);
    if (expr == NULL || computeType == NULL || MPSGraphMSLStorageType(outputType) == NULL)
        return NULL;
    for (unsigned i = 0; i < op->arity; i++) {
        if (MPSGraphMSLStorageType(inputTypes[i]) == NULL)
            return NULL;
    }

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t, "typedef %s CT;\n", computeType);
    MPSGraphMSLAppend(&t, "typedef %s ST;\n\n", MPSGraphMSLStorageType(sourceType));
    switch (MPSGraphTypeClassOf(sourceType)) {
        case MPSGraphTypeClassFloat: appendFloatHelpers(&t); break;
        case MPSGraphTypeClassSigned: appendIntegerHelpers(&t, 1); break;
        case MPSGraphTypeClassUnsigned: appendIntegerHelpers(&t, 0); break;
        default: break;
    }
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    uint shape[%d];\n"
        "    uint stride0[%d];\n"
        "    uint stride1[%d];\n"
        "    uint stride2[%d];\n"
        "};\n\n",
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK);
    MPSGraphMSLAppend(&t, "kernel void mpsgraph_elementwise(\n");
    for (unsigned i = 0; i < op->arity; i++)
        MPSGraphMSLAppend(&t, "    device const %s *in%u [[buffer(%u)]],\n", MPSGraphMSLStorageType(inputTypes[i]), i, i);
    MPSGraphMSLAppend(&t,
        "    device %s *out [[buffer(%u)]],\n"
        "    constant Params &p [[buffer(%u)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n",
        MPSGraphMSLStorageType(outputType), (unsigned)op->arity, (unsigned)op->arity + 1);
    appendCoordinateLoop(&t, op->arity, strides, indices);
    for (unsigned i = 0; i < op->arity; i++) {
        if (op->boolInputs & (1u << i))
            MPSGraphMSLAppend(&t, "    bool %s = bool(in%u[%s]);\n", names[i], i, indices[i]);
        else
            MPSGraphMSLAppend(&t, "    CT %s = CT(in%u[%s]);\n", names[i], i, indices[i]);
    }
    MPSGraphMSLAppend(&t, "    out[gid] = ");
    MPSGraphMSLAppendStore(&t, outputType, expr);
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

// ---- strided copy ----

static void appendConvertedLoad(MPSGraphMSLText *t, uint32_t srcType, uint32_t dstType, const char *load)
{
    if (dstType == MPSGraphDTBool) {
        MPSGraphMSLAppend(t, "uchar(%s != 0 ? 1 : 0)", load);
    } else if (srcType == dstType) {
        MPSGraphMSLAppend(t, "%s", load);
    } else {
        MPSGraphMSLAppend(t, "%s(%s)", MPSGraphMSLStorageType(dstType), load);
    }
}

char *MPSGraphMSLCopy(uint32_t srcType, uint32_t dstType)
{
    const char *srcStorage = MPSGraphMSLStorageType(srcType);
    const char *dstStorage = MPSGraphMSLStorageType(dstType);
    if (srcStorage == NULL || dstStorage == NULL)
        return NULL;
    if (((srcType | dstType) & MPSGraphDTComplexBit) != 0 && srcType != dstType)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    int srcOffset;\n"
        "    int dstOffset;\n"
        "    uint shape[%d];\n"
        "    int srcStride[%d];\n"
        "    uint srcMod[%d];\n"
        "    int dstStride[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_copy(\n"
        "    device const %s *src [[buffer(0)]],\n"
        "    device %s *dst [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rem = gid;\n"
        "    int si = p.srcOffset;\n"
        "    int di = p.dstOffset;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.shape[d];\n"
        "        rem = rem / p.shape[d];\n"
        "        uint sc = p.srcMod[d] != 0 ? co %% p.srcMod[d] : co;\n"
        "        si += int(sc) * p.srcStride[d];\n"
        "        di += int(co) * p.dstStride[d];\n"
        "    }\n"
        "    dst[di] = ",
        MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK, MPSGRAPH_MAX_RANK,
        srcStorage, dstStorage);
    appendConvertedLoad(&t, srcType, dstType, "src[si]");
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

// ---- coordinate ----

char *MPSGraphMSLCoordinate(uint32_t outputType)
{
    const char *storage = MPSGraphMSLStorageType(outputType);
    if (storage == NULL)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint rank;\n"
        "    uint axis;\n"
        "    uint shape[%d];\n"
        "};\n\n"
        "kernel void mpsgraph_coordinate(\n"
        "    device %s *out [[buffer(0)]],\n"
        "    constant Params &p [[buffer(1)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rem = gid;\n"
        "    uint value = 0;\n"
        "    for (uint k = p.rank; k > 0; k--) {\n"
        "        uint d = k - 1;\n"
        "        uint co = rem %% p.shape[d];\n"
        "        rem = rem / p.shape[d];\n"
        "        if (d == p.axis) value = co;\n"
        "    }\n"
        "    out[gid] = ",
        MPSGRAPH_MAX_RANK, storage);
    MPSGraphMSLAppendStore(&t, outputType, "value");
    MPSGraphMSLAppend(&t, ";\n}\n");
    return MPSGraphMSLFinish(&t);
}

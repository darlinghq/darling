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

// MSL for MPSGraphRandomOps and MPSGraphQuantizationOps.
//
// Random numbers come from the Philox 4x32 counter-based generator with 10 rounds, as published in
// J. K. Salmon, M. A. Moraes, R. O. Dror, D. E. Shaw, "Parallel random numbers: as easy as 1, 2, 3",
// SC 2011. Element i takes word i % 4 of the block at counter + i / 4, so results depend only on the
// state, not on how the threads are scheduled. Apple's streams are not specified, so the values
// differ from macOS; the distributions are the documented ones.

#include "MPSGraphIndexMSL.h"
#include "MPSGraphMSLInternal.h"

#include <stdlib.h>

static void appendPhilox(MPSGraphMSLText *t)
{
    MPSGraphMSLAppend(t,
        "static inline void philox(thread uint *c, uint k0, uint k1) {\n"
        "    for (uint round = 0; round < 10; round++) {\n"
        "        ulong m0 = ulong(0xD2511F53u) * ulong(c[0]);\n"
        "        ulong m1 = ulong(0xCD9E8D57u) * ulong(c[2]);\n"
        "        uint n0 = uint(m1 >> 32) ^ c[1] ^ k0;\n"
        "        uint n2 = uint(m0 >> 32) ^ c[3] ^ k1;\n"
        "        c[1] = uint(m1);\n"
        "        c[3] = uint(m0);\n"
        "        c[0] = n0;\n"
        "        c[2] = n2;\n"
        "        k0 += 0x9E3779B9u;\n"
        "        k1 += 0xBB67AE85u;\n"
        "    }\n"
        "}\n\n"
        "// the 128-bit counter in state plus n\n"
        "static inline void advance(device const uint *state, uint n, thread uint *c) {\n"
        "    uint carry = n;\n"
        "    for (uint k = 0; k < 4; k++) {\n"
        "        c[k] = state[k] + carry;\n"
        "        carry = c[k] < carry ? 1 : 0;\n"
        "    }\n"
        "}\n\n");
}

static void appendNormalHelpers(MPSGraphMSLText *t)
{
    // erf: Abramowitz and Stegun 7.1.26. erfinv: the single-precision polynomials of M. Giles,
    // "Approximating the erfinv function", GPU Computing Gems, Jade edition, 2011.
    MPSGraphMSLAppend(t,
        "static inline float erfApproximation(float x) {\n"
        "    float ax = fabs(x);\n"
        "    float t = 1.0f / (1.0f + 0.3275911f * ax);\n"
        "    float poly = ((((1.061405429f * t - 1.453152027f) * t + 1.421413741f) * t - 0.284496736f) * t + 0.254829592f) * t;\n"
        "    float y = 1.0f - poly * exp(-ax * ax);\n"
        "    return x < 0.0f ? -y : y;\n"
        "}\n"
        "static inline float erfinvApproximation(float x) {\n"
        "    float w = -log((1.0f - x) * (1.0f + x));\n"
        "    float p;\n"
        "    if (w < 5.0f) {\n"
        "        w = w - 2.5f;\n"
        "        p = 2.81022636e-08f;\n"
        "        p = 3.43273939e-07f + p * w;\n"
        "        p = -3.5233877e-06f + p * w;\n"
        "        p = -4.39150654e-06f + p * w;\n"
        "        p = 0.00021858087f + p * w;\n"
        "        p = -0.00125372503f + p * w;\n"
        "        p = -0.00417768164f + p * w;\n"
        "        p = 0.246640727f + p * w;\n"
        "        p = 1.50140941f + p * w;\n"
        "    } else {\n"
        "        w = sqrt(w) - 3.0f;\n"
        "        p = -0.000200214257f;\n"
        "        p = 0.000100950558f + p * w;\n"
        "        p = 0.00134934322f + p * w;\n"
        "        p = -0.00367342844f + p * w;\n"
        "        p = 0.00573950773f + p * w;\n"
        "        p = -0.0076224613f + p * w;\n"
        "        p = 0.00943887047f + p * w;\n"
        "        p = 1.00167406f + p * w;\n"
        "        p = 2.83297682f + p * w;\n"
        "    }\n"
        "    return p * x;\n"
        "}\n\n");
}

char *MPSGraphMSLRandom(MPSGraphRandomKind kind, uint32_t outputType, size_t elementSize)
{
    const char *storage = NULL;
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(outputType);
    // the types whose kept values dropout can scale; others are copied as bits
    int scaled = kind == MPSGraphRandomDropout &&
                 (outputType == MPSGraphDTFloat32 || outputType == MPSGraphDTFloat16);
    if (scaled) {
        storage = MPSGraphMSLStorageType(outputType);
    } else if (kind == MPSGraphRandomDropout) {
        storage = elementSize == 1 ? "uchar" : elementSize == 2 ? "ushort" : elementSize == 4 ? "uint"
                : elementSize == 8 ? "ulong" : NULL;
    } else if (cls == MPSGraphTypeClassFloat ||
               (kind == MPSGraphRandomUniform && outputType == MPSGraphDTInt32)) {
        storage = MPSGraphMSLStorageType(outputType);
    }
    if (storage == NULL || kind >= MPSGraphRandomKindCount)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count; float minimum; float maximum; float mean; float deviation;\n"
        "    int minimumInteger; int maximumInteger; uint stateWords;\n"
        "};\n\n");
    appendPhilox(&t);
    if (kind == MPSGraphRandomNormalInverseCDF || kind == MPSGraphRandomTruncatedNormal)
        appendNormalHelpers(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_random(\n"
        "    device const uint *state [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    device uint *next [[buffer(2)]],\n",
        storage);
    if (kind == MPSGraphRandomDropout) {
        MPSGraphMSLAppend(&t,
            "    device const %s *in [[buffer(3)]],\n"
            "    device const float *rate [[buffer(4)]],\n"
            "    constant Params &p [[buffer(5)]],\n",
            storage);
    } else {
        MPSGraphMSLAppend(&t, "    constant Params &p [[buffer(3)]],\n");
    }
    MPSGraphMSLAppend(&t,
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    uint c[4];\n"
        "    if (gid == 0) {\n"
        "        advance(state, (p.count + 3) / 4, c);\n"
        "        next[0] = c[0]; next[1] = c[1]; next[2] = c[2]; next[3] = c[3];\n"
        "        for (uint k = 4; k < p.stateWords; k++) next[k] = state[k];\n"
        "    }\n"
        "    if (gid >= p.count) return;\n"
        "    advance(state, gid / 4, c);\n"
        "    philox(c, state[4], state[5]);\n"
        "    uint word = c[gid %% 4];\n");
    switch (kind) {
        case MPSGraphRandomUniform:
            if (outputType == MPSGraphDTInt32) {
                MPSGraphMSLAppend(&t,
                    "    uint span = uint(p.maximumInteger) - uint(p.minimumInteger) + 1;\n"
                    "    uint offset = span == 0 ? word : uint((ulong(word) * ulong(span)) >> 32);\n"
                    "    out[gid] = int(uint(p.minimumInteger) + offset);\n");
            } else {
                MPSGraphMSLAppend(&t,
                    "    float u = float(word >> 8) * 5.9604644775390625e-08f;\n"
                    "    out[gid] = %s(p.minimum + u * (p.maximum - p.minimum));\n",
                    storage);
            }
            break;
        case MPSGraphRandomNormalInverseCDF:
            MPSGraphMSLAppend(&t,
                "    float u = (float(word >> 9) + 0.5f) * 1.1920928955078125e-07f;\n"
                "    float z = 1.41421356237f * erfinvApproximation(2.0f * u - 1.0f);\n"
                "    out[gid] = %s(p.mean + p.deviation * z);\n",
                storage);
            break;
        case MPSGraphRandomNormalBoxMuller:
            MPSGraphMSLAppend(&t,
                "    uint first = gid %% 4 < 2 ? 0 : 2;\n"
                "    float u1 = (float(c[first] >> 8) + 1.0f) * 5.9604644775390625e-08f;\n"
                "    float u2 = float(c[first + 1] >> 8) * 5.9604644775390625e-08f;\n"
                "    float radius = sqrt(-2.0f * log(u1));\n"
                "    float angle = 6.28318530718f * u2;\n"
                "    float z = radius * (gid %% 2 == 0 ? cos(angle) : sin(angle));\n"
                "    (void)word;\n"
                "    out[gid] = %s(p.mean + p.deviation * z);\n",
                storage);
            break;
        case MPSGraphRandomTruncatedNormal:
            MPSGraphMSLAppend(&t,
                "    float u = (float(word >> 9) + 0.5f) * 1.1920928955078125e-07f;\n"
                "    float a = (p.minimum - p.mean) / p.deviation;\n"
                "    float b = (p.maximum - p.mean) / p.deviation;\n"
                "    float low = 0.5f * (1.0f + erfApproximation(a * 0.70710678118f));\n"
                "    float high = 0.5f * (1.0f + erfApproximation(b * 0.70710678118f));\n"
                "    float q = clamp(2.0f * (low + u * (high - low)) - 1.0f, -0.99999994f, 0.99999994f);\n"
                "    float z = clamp(1.41421356237f * erfinvApproximation(q), a, b);\n"
                "    out[gid] = %s(p.mean + p.deviation * z);\n",
                storage);
            break;
        default:
            MPSGraphMSLAppend(&t,
                "    float u = float(word >> 8) * 5.9604644775390625e-08f;\n"
                "    out[gid] = u < rate[0] ? %s(0) : ",
                storage);
            // QUIRK: dropout scales the values it keeps by 1 / rate, where rate is the fraction it
            // drops (rate 0 gives infinity, and NaN for zeros). The header only describes zeroing.
            // Evidence: black-box observation on macOS 27.3 arm64 (tier 2), float32 and float16.
            // Test: test_quirk_dropout_scales_by_inverse_rate.
            if (scaled)
                MPSGraphMSLAppend(&t, "%s(float(in[gid]) / rate[0]);\n", storage);
            else
                MPSGraphMSLAppend(&t, "in[gid];\n");
            break;
    }
    MPSGraphMSLAppend(&t, "}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLQuantize(int dequantize, uint32_t inputType, uint32_t scaleType, uint32_t outputType)
{
    uint32_t integerType = dequantize ? inputType : outputType;
    uint32_t floatType = dequantize ? outputType : inputType;
    if ((integerType != MPSGraphDTInt8 && integerType != MPSGraphDTUInt8) ||
        MPSGraphTypeClassOf(floatType) != MPSGraphTypeClassFloat ||
        MPSGraphTypeClassOf(scaleType) != MPSGraphTypeClassFloat)
        return NULL;
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params { uint count; uint blockwise; uint inner; uint length; uint block; uint zeroPointScalar; };\n\n"
        "kernel void mpsgraph_quantize(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device const %s *scale [[buffer(1)]],\n"
        "    device const %s *zero [[buffer(2)]],\n"
        "    device %s *out [[buffer(3)]],\n"
        "    constant Params &p [[buffer(4)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint s = p.blockwise != 0 ? (gid / p.length) * (p.length / p.block) + (gid %% p.length) / p.block\n"
        "                              : (gid / p.inner) %% p.length;\n"
        "    float z = float(zero[p.zeroPointScalar != 0 ? 0 : s]);\n",
        MPSGraphMSLStorageType(inputType), MPSGraphMSLStorageType(scaleType),
        MPSGraphMSLStorageType(integerType), MPSGraphMSLStorageType(outputType));
    if (dequantize) {
        MPSGraphMSLAppend(&t, "    out[gid] = %s(float(scale[s]) * (float(in[gid]) - z));\n",
                          MPSGraphMSLStorageType(outputType));
    } else {
        int isSigned = outputType == MPSGraphDTInt8;
        MPSGraphMSLAppend(&t,
            "    float q = round(float(in[gid]) / float(scale[s])) + z;\n"
            "    out[gid] = %s(isnan(q) ? 0.0f : clamp(q, %s, %s));\n",
            MPSGraphMSLStorageType(outputType), isSigned ? "-128.0f" : "0.0f", isSigned ? "127.0f" : "255.0f");
    }
    MPSGraphMSLAppend(&t, "}\n");
    return MPSGraphMSLFinish(&t);
}

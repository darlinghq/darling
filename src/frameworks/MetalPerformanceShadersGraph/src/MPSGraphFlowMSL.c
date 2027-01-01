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

#include "MPSGraphFlowMSL.h"
#include "MPSGraphMSLInternal.h"

// ---- Fourier transform ----

char *MPSGraphMSLDFT(uint32_t inputType, uint32_t outputType)
{
    const char *in = MPSGraphMSLStorageType(inputType);
    const char *out = MPSGraphMSLStorageType(outputType);
    if (in == NULL || out == NULL)
        return NULL;
    int inComplex = (inputType & MPSGraphDTComplexBit) != 0;
    int outComplex = (outputType & MPSGraphDTComplexBit) != 0;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "struct Params {\n"
        "    uint count;\n"
        "    uint stride;\n"
        "    uint inAxis;\n"
        "    uint outAxis;\n"
        "    uint length;\n"
        "    int sign;\n"
        "    float scale;\n"
        "};\n\n"
        "kernel void mpsgraph_dft(\n"
        "    device const %s *in [[buffer(0)]],\n"
        "    device %s *out [[buffer(1)]],\n"
        "    constant Params &p [[buffer(2)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint inner = gid %% p.stride;\n"
        "    uint rest = gid / p.stride;\n"
        "    uint mu = rest %% p.outAxis;\n"
        "    uint base = (rest / p.outAxis) * p.inAxis * p.stride + inner;\n"
        "    float2 sum = float2(0.0f, 0.0f);\n"
        "    uint phase = 0;\n" // (mu * nu) mod length, kept small so that the angle stays exact
        "    for (uint nu = 0; nu < p.length; nu++) {\n"
        "        bool mirrored = nu >= p.inAxis;\n"
        "        uint at = base + (mirrored ? p.length - nu : nu) * p.stride;\n",
        in, out);
    if (inComplex)
        MPSGraphMSLAppend(&t,
            "        float2 x = float2(in[at]);\n"
            "        if (mirrored) x.y = -x.y;\n");
    else
        MPSGraphMSLAppend(&t, "        float2 x = float2(float(in[at]), 0.0f);\n");
    MPSGraphMSLAppend(&t,
        "        float angle = float(p.sign) * 6.28318530717958647692f * (float(phase) / float(p.length));\n"
        "        float c = cos(angle);\n"
        "        float s = sin(angle);\n"
        "        sum += float2(x.x * c - x.y * s, x.x * s + x.y * c);\n"
        "        phase += mu;\n"
        "        if (phase >= p.length) phase -= p.length;\n"
        "    }\n"
        "    sum *= p.scale;\n");
    if (outComplex)
        MPSGraphMSLAppend(&t, "    out[gid] = %s(sum);\n}\n", out);
    else
        MPSGraphMSLAppend(&t, "    out[gid] = %s(sum.x);\n}\n", out);
    return MPSGraphMSLFinish(&t);
}

// ---- sparse ----

char *MPSGraphMSLSparseScatter(uint32_t dataType)
{
    const char *storage = MPSGraphMSLStorageType(dataType);
    MPSGraphTypeClass cls = MPSGraphTypeClassOf(dataType);
    if (storage == NULL || cls == MPSGraphTypeClassUnsupported || cls == MPSGraphTypeClassBool)
        return NULL;

    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    MPSGraphMSLPrologue(&t);
    MPSGraphMSLAppend(&t,
        "typedef %s CT;\n\n"
        "struct Params {\n"
        "    uint storage;\n"
        "    uint rows;\n"
        "    uint columns;\n"
        "    uint values;\n"
        "};\n\n"
        "kernel void mpsgraph_sparse_scatter(\n"
        "    device const %s *values [[buffer(0)]],\n"
        "    device const int *first [[buffer(1)]],\n"
        "    device const int *second [[buffer(2)]],\n"
        "    device %s *out [[buffer(3)]],\n"
        "    constant Params &p [[buffer(4)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid != 0) return;\n"
        // COO: first holds row indices, second column indices
        "    if (p.storage == 0) {\n"
        "        for (uint i = 0; i < p.values; i++) {\n"
        "            uint r = uint(first[i]);\n"
        "            uint c = uint(second[i]);\n"
        "            if (r < p.rows && c < p.columns) {\n"
        "                uint at = r * p.columns + c;\n"
        "                out[at] = %s(CT(out[at]) + CT(values[i]));\n"
        "            }\n"
        "        }\n"
        "        return;\n"
        "    }\n"
        // CSC (1): first holds row indices, second the column starts; CSR (2): column indices and
        // row starts
        "    bool byColumn = p.storage == 1;\n"
        "    uint major = byColumn ? p.columns : p.rows;\n"
        "    uint minor = byColumn ? p.rows : p.columns;\n"
        "    for (uint m = 0; m < major; m++) {\n"
        "        int begin = max(second[m], 0);\n"
        "        int end = min(second[m + 1], int(p.values));\n"
        "        for (int i = begin; i < end; i++) {\n"
        "            uint n = uint(first[i]);\n"
        "            if (n >= minor) continue;\n"
        "            uint at = byColumn ? n * p.columns + m : m * p.columns + n;\n"
        "            out[at] = %s(CT(out[at]) + CT(values[i]));\n"
        "        }\n"
        "    }\n"
        "}\n",
        MPSGraphMSLComputeType(dataType), storage, storage, storage, storage);
    return MPSGraphMSLFinish(&t);
}

// ---- recurrent networks ----

static void appendRNNCommon(MPSGraphMSLText *t)
{
    MPSGraphMSLPrologue(t);
    MPSGraphMSLAppend(t,
        "struct Params {\n"
        "    uint T, N, H;\n"
        "    uint X;\n"
        "    uint dirs, dir;\n"
        "    uint gates;\n"
        "    uint kind;\n"
        "    uint step;\n"
        "    uint t;\n"
        "    uint previous;\n"
        "    uint hasWeights;\n"
        "    uint activation[4];\n"
        "    uint outputActivation;\n"
        "    uint gi, gf, gz, go, gr;\n"
        "    uint flipZ;\n"
        "    uint resetAfter;\n"
        "    uint grad;\n"
        "    uint count;\n"
        "};\n\n"
        "static inline float activate(uint kind, float x) {\n"
        "    if (kind == 1) return max(x, 0.0f);\n"
        "    if (kind == 2) return tanh(x);\n"
        "    if (kind == 3) return 1.0f / (1.0f + exp(-x));\n"
        // the hard sigmoid's slope and offset are not documented; observed on macOS 27.3
        "    if (kind == 4) return clamp(0.2f * x + 0.5f, 0.0f, 1.0f);\n"
        "    return x;\n"
        "}\n\n"
        // the derivative from the activation's result
        "static inline float derivative(uint kind, float y) {\n"
        "    if (kind == 1) return y > 0.0f ? 1.0f : 0.0f;\n"
        "    if (kind == 2) return 1.0f - y * y;\n"
        "    if (kind == 3) return y * (1.0f - y);\n"
        "    if (kind == 4) return (y > 0.0f && y < 1.0f) ? 0.2f : 0.0f;\n"
        "    return 1.0f;\n"
        "}\n\n");
}

char *MPSGraphMSLRNNForward(void)
{
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    appendRNNCommon(&t);
    // index of (time, batch, unit of this direction) in a [T, N, dirs * H] tensor
    MPSGraphMSLAppend(&t,
        "#define AT(time, n, k) (((time) * p.N + (n)) * p.dirs * p.H + p.dir * p.H + (k))\n"
        "#define ROW(g, k) (p.dir * p.gates * p.H + (g) * p.H + (k))\n\n"
        // the gate's input from the source and bias
        "#define GATE_INPUT(g) float gi_##g = 0.0f; { \\\n"
        "    uint row = ROW(g, k); \\\n"
        "    if (p.hasWeights != 0) { \\\n"
        "        for (uint i = 0; i < p.X; i++) gi_##g += W[row * p.X + i] * x[(p.t * p.N + n) * p.X + i]; \\\n"
        "    } else { \\\n"
        "        gi_##g = x[(p.t * p.N + n) * p.X + row]; \\\n"
        "    } \\\n"
        "    gi_##g += b[row]; }\n\n"
        "#define BUFFERS \\\n"
        "    device const float *x [[buffer(0)]], \\\n"
        "    device const float *R [[buffer(1)]], \\\n"
        "    device const float *W [[buffer(2)]], \\\n"
        "    device const float *b [[buffer(3)]], \\\n"
        "    device const float *peephole [[buffer(4)]], \\\n"
        "    device const float *b2 [[buffer(5)]], \\\n"
        "    device const float *h0 [[buffer(6)]], \\\n"
        "    device const float *c0 [[buffer(7)]], \\\n"
        "    device const float *mask [[buffer(8)]], \\\n"
        "    device float *h [[buffer(9)]], \\\n"
        "    device float *cell [[buffer(10)]], \\\n"
        "    device float *z [[buffer(11)]], \\\n"
        "    constant Params &p [[buffer(12)]], \\\n"
        "    uint gid [[thread_position_in_grid]]\n\n"
        "#define PREVIOUS(j) (p.step == 0 ? h0[n * p.dirs * p.H + p.dir * p.H + (j)] : h[AT(p.previous, n, j)])\n"
        "#define MASK(j) mask[n * p.dirs * p.H + p.dir * p.H + (j)]\n\n"
        // the recurrent term of gate g for unit k
        "#define RECURRENT(g, sum, u) \\\n"
        "    for (uint j = 0; j < p.H; j++) sum += R[ROW(g, k) * p.H + j] * (u);\n\n");

    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_rnn_forward0(BUFFERS)\n"
        "{\n"
        "    if (gid >= p.N * p.H) return;\n"
        "    uint n = gid / p.H;\n"
        "    uint k = gid %% p.H;\n"
        "    uint zAt = ((p.t * p.N + n) * p.dirs * p.gates + p.dir * p.gates) * p.H + k;\n"
        "    if (p.kind == 0) {\n"
        "        GATE_INPUT(0)\n"
        "        float a = gi_0;\n"
        "        RECURRENT(0, a, PREVIOUS(j) * MASK(j))\n"
        "        z[zAt] = a;\n"
        "        h[AT(p.t, n, k)] = activate(p.activation[0], a);\n"
        "    } else if (p.kind == 1) {\n"
        "        float previousCell = p.step == 0 ? c0[n * p.dirs * p.H + p.dir * p.H + k] : cell[AT(p.previous, n, k)];\n"
        "        float y[4];\n"
        "        float outputInput = 0.0f;\n"
        "        for (uint g = 0; g < 4; g++) {\n"
        "            GATE_INPUT(g)\n"
        "            float a = gi_g;\n"
        "            RECURRENT(g, a, PREVIOUS(j) * MASK(j))\n"
        "            if (g == p.go) {\n"
        "                outputInput = a;\n"
        "                continue;\n"
        "            }\n"
        "            a += peephole[ROW(g, k)] * previousCell;\n"
        "            y[g] = activate(p.activation[g], a);\n"
        "            z[zAt + g * p.H] = y[g];\n"
        "        }\n"
        "        float c = y[p.gf] * previousCell + y[p.gi] * y[p.gz];\n"
        // QUIRK: the output gate's peephole reads the new cell state, not the previous one as the
        // other gates and the header's formula do. Evidence: black-box observation on macOS 27.3
        // arm64 (tier 2), forward and gradients. Test: test_quirk_lstm_peephole.
        "        y[p.go] = activate(p.activation[p.go], outputInput + peephole[ROW(p.go, k)] * c);\n"
        "        z[zAt + p.go * p.H] = y[p.go];\n"
        "        cell[AT(p.t, n, k)] = c;\n"
        "        h[AT(p.t, n, k)] = y[p.go] * activate(p.outputActivation, c);\n"
        "    } else {\n"
        "        for (uint s = 0; s < 2; s++) {\n"
        "            uint g = s == 0 ? p.gz : p.gr;\n"
        "            GATE_INPUT(g)\n"
        "            float a = gi_g;\n"
        "            RECURRENT(g, a, PREVIOUS(j) * MASK(j))\n"
        "            z[zAt + g * p.H] = activate(p.activation[g], a);\n"
        "        }\n"
        "    }\n"
        "}\n\n"
        // GRU's candidate, once every unit's reset gate is known
        "kernel void mpsgraph_rnn_forward1(BUFFERS)\n"
        "{\n"
        "    if (gid >= p.N * p.H) return;\n"
        "    uint n = gid / p.H;\n"
        "    uint k = gid %% p.H;\n"
        "    uint zBase = ((p.t * p.N + n) * p.dirs * p.gates + p.dir * p.gates) * p.H;\n"
        "    float update = z[zBase + p.gz * p.H + k];\n"
        "    float c = 0.0f;\n"
        "    if (p.resetAfter != 0) {\n"
        "        RECURRENT(p.go, c, PREVIOUS(j) * MASK(j))\n"
        "        c = (c + b2[p.dir * p.H + k]) * z[zBase + p.gr * p.H + k];\n"
        "    } else {\n"
        "        RECURRENT(p.go, c, PREVIOUS(j) * z[zBase + p.gr * p.H + j] * MASK(j))\n"
        "    }\n"
        "    GATE_INPUT(2)\n"
        "    float candidate = activate(p.activation[p.go], c + gi_2);\n"
        "    z[zBase + p.go * p.H + k] = candidate;\n"
        "    float previous = PREVIOUS(k);\n"
        "    h[AT(p.t, n, k)] = p.flipZ != 0 ? (1.0f - update) * previous + update * candidate\n"
        "                                    : update * previous + (1.0f - update) * candidate;\n"
        "}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLRNNBackward(void)
{
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    appendRNNCommon(&t);
    MPSGraphMSLAppend(&t,
        "#define AT(time, n, k) (((time) * p.N + (n)) * p.dirs * p.H + p.dir * p.H + (k))\n"
        "#define ROW(g, k) (p.dir * p.gates * p.H + (g) * p.H + (k))\n"
        "#define GATE(time, n, g, k) (((time) * p.N + (n)) * p.dirs * p.gates * p.H + ROW(g, k))\n"
        "#define BATCH(n, k) ((n) * p.dirs * p.H + p.dir * p.H + (k))\n"
        "#define BUFFERS \\\n"
        "    device const float *R [[buffer(0)]], \\\n"
        "    device const float *peephole [[buffer(1)]], \\\n"
        "    device const float *b2 [[buffer(2)]], \\\n"
        "    device const float *h0 [[buffer(3)]], \\\n"
        "    device const float *c0 [[buffer(4)]], \\\n"
        "    device const float *mask [[buffer(5)]], \\\n"
        "    device const float *z [[buffer(6)]], \\\n"
        "    device const float *fwd [[buffer(7)]], \\\n"
        "    device const float *sourceGradient [[buffer(8)]], \\\n"
        "    device float *carry [[buffer(9)]], \\\n"
        "    device float *carryCell [[buffer(10)]], \\\n"
        "    device float *direct [[buffer(11)]], \\\n"
        "    device float *da [[buffer(12)]], \\\n"
        "    device float *daR [[buffer(13)]], \\\n"
        "    device float *u [[buffer(14)]], \\\n"
        "    device float *cp [[buffer(15)]], \\\n"
        "    constant Params &p [[buffer(16)]], \\\n"
        "    uint gid [[thread_position_in_grid]]\n\n"
        // the state before this step, as the forward pass had it
        "static inline float previousState(constant Params &p, device const float *h0, device const float *c0,\n"
        "                                  device const float *z, device const float *fwd, uint n, uint k) {\n"
        "    if (p.step == 0) return h0[BATCH(n, k)];\n"
        "    if (p.kind == 2) return fwd[AT(p.previous, n, k)];\n"
        "    if (p.kind == 1)\n"
        "        return z[GATE(p.previous, n, p.go, k)] * activate(p.outputActivation, fwd[AT(p.previous, n, k)]);\n"
        "    return activate(p.activation[0], z[GATE(p.previous, n, 0, k)]);\n"
        "}\n"
        "#define PREVIOUS(j) previousState(p, h0, c0, z, fwd, n, (j))\n\n");

    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_rnn_backward1(BUFFERS)\n"
        "{\n"
        "    if (gid >= p.N * p.H) return;\n"
        "    uint n = gid / p.H;\n"
        "    uint k = gid %% p.H;\n"
        "    float dh = sourceGradient[AT(p.t, n, k)] + carry[n * p.H + k];\n"
        "    float previous = PREVIOUS(k);\n"
        "    float m = mask[BATCH(n, k)];\n"
        "    for (uint g = 0; g < p.gates; g++) u[GATE(p.t, n, g, k)] = previous * m;\n"
        "    float kept = 0.0f;\n" // state gradient passed straight to the previous state (GRU)
        "    if (p.kind == 0) {\n"
        "        float g0 = dh * derivative(p.activation[0], activate(p.activation[0], z[GATE(p.t, n, 0, k)]));\n"
        "        da[GATE(p.t, n, 0, k)] = g0;\n"
        "        daR[GATE(p.t, n, 0, k)] = g0;\n"
        "    } else if (p.kind == 1) {\n"
        "        float c = fwd[AT(p.t, n, k)];\n"
        "        float previousCell = p.step == 0 ? c0[BATCH(n, k)] : fwd[AT(p.previous, n, k)];\n"
        "        cp[AT(p.t, n, k)] = previousCell;\n"
        "        float y[4];\n"
        "        for (uint g = 0; g < 4; g++) y[g] = z[GATE(p.t, n, g, k)];\n"
        "        float gc = activate(p.outputActivation, c);\n"
        "        float dc = carryCell[n * p.H + k] + dh * y[p.go] * derivative(p.outputActivation, gc);\n"
        "        float dy[4];\n"
        "        dy[p.go] = dh * gc;\n"
        // the output gate saw the new cell (the quirk in mpsgraph_rnn_forward0)
        "        dc += peephole[ROW(p.go, k)] * dy[p.go] * derivative(p.activation[p.go], y[p.go]);\n"
        "        dy[p.gi] = dc * y[p.gz];\n"
        "        dy[p.gz] = dc * y[p.gi];\n"
        "        dy[p.gf] = dc * previousCell;\n"
        "        float dPreviousCell = dc * y[p.gf];\n"
        "        for (uint g = 0; g < 4; g++) {\n"
        "            float v = dy[g] * derivative(p.activation[g], y[g]);\n"
        "            da[GATE(p.t, n, g, k)] = v;\n"
        "            daR[GATE(p.t, n, g, k)] = v;\n"
        "            if (g != p.go) dPreviousCell += peephole[ROW(g, k)] * v;\n"
        "        }\n"
        "        carryCell[n * p.H + k] = dPreviousCell;\n"
        "    } else {\n"
        "        float update = z[GATE(p.t, n, p.gz, k)];\n"
        "        float reset = z[GATE(p.t, n, p.gr, k)];\n"
        "        float candidate = z[GATE(p.t, n, p.go, k)];\n"
        "        float fromPrevious = p.flipZ != 0 ? 1.0f - update : update;\n"
        "        kept = dh * fromPrevious;\n"
        "        float dUpdate = dh * (p.flipZ != 0 ? candidate - previous : previous - candidate);\n"
        "        float vz = dUpdate * derivative(p.activation[p.gz], update);\n"
        "        float vo = dh * (1.0f - fromPrevious) * derivative(p.activation[p.go], candidate);\n"
        "        da[GATE(p.t, n, p.gz, k)] = vz;\n"
        "        daR[GATE(p.t, n, p.gz, k)] = vz;\n"
        "        da[GATE(p.t, n, p.go, k)] = vo;\n"
        "        if (p.resetAfter != 0) {\n"
        "            float q = b2[p.dir * p.H + k];\n"
        "            for (uint j = 0; j < p.H; j++) q += R[ROW(p.go, k) * p.H + j] * PREVIOUS(j) * mask[BATCH(n, j)];\n"
        "            daR[GATE(p.t, n, p.go, k)] = vo * reset;\n"
        "            float vr = vo * q * derivative(p.activation[p.gr], reset);\n"
        "            da[GATE(p.t, n, p.gr, k)] = vr;\n"
        "            daR[GATE(p.t, n, p.gr, k)] = vr;\n"
        "        } else {\n"
        "            daR[GATE(p.t, n, p.go, k)] = vo;\n"
        "            u[GATE(p.t, n, p.go, k)] = previous * reset * m;\n"
        "        }\n"
        "    }\n"
        "    direct[n * p.H + k] = kept;\n"
        "}\n\n"
        // GRU without resetAfter: the reset gate's gradient needs every unit's candidate gradient
        "kernel void mpsgraph_rnn_backward2(BUFFERS)\n"
        "{\n"
        "    if (gid >= p.N * p.H) return;\n"
        "    uint n = gid / p.H;\n"
        "    uint j = gid %% p.H;\n"
        "    float q = 0.0f;\n"
        "    for (uint k = 0; k < p.H; k++) q += daR[GATE(p.t, n, p.go, k)] * R[ROW(p.go, k) * p.H + j];\n"
        "    float reset = z[GATE(p.t, n, p.gr, j)];\n"
        "    float v = q * PREVIOUS(j) * mask[BATCH(n, j)] * derivative(p.activation[p.gr], reset);\n"
        "    da[GATE(p.t, n, p.gr, j)] = v;\n"
        "    daR[GATE(p.t, n, p.gr, j)] = v;\n"
        "}\n\n"
        "kernel void mpsgraph_rnn_backward3(BUFFERS)\n"
        "{\n"
        "    if (gid >= p.N * p.H) return;\n"
        "    uint n = gid / p.H;\n"
        "    uint j = gid %% p.H;\n"
        "    float total = direct[n * p.H + j];\n"
        "    for (uint g = 0; g < p.gates; g++) {\n"
        "        float sum = 0.0f;\n"
        "        for (uint k = 0; k < p.H; k++) sum += daR[GATE(p.t, n, g, k)] * R[ROW(g, k) * p.H + j];\n"
        "        float m = mask[BATCH(n, j)];\n"
        "        if (p.kind == 2 && p.resetAfter == 0 && g == p.go) m *= z[GATE(p.t, n, p.gr, j)];\n"
        "        total += m * sum;\n"
        "    }\n"
        "    carry[n * p.H + j] = total;\n"
        "}\n");
    return MPSGraphMSLFinish(&t);
}

char *MPSGraphMSLRNNWeights(void)
{
    MPSGraphMSLText t;
    MPSGraphMSLInit(&t);
    appendRNNCommon(&t);
    MPSGraphMSLAppend(&t,
        "kernel void mpsgraph_rnn_weights(\n"
        "    device const float *da [[buffer(0)]],\n"
        "    device const float *daR [[buffer(1)]],\n"
        "    device const float *u [[buffer(2)]],\n"
        "    device const float *x [[buffer(3)]],\n"
        "    device const float *W [[buffer(4)]],\n"
        "    device const float *cp [[buffer(5)]],\n"
        "    device float *out [[buffer(6)]],\n"
        "    device const float *cell [[buffer(7)]],\n"
        "    constant Params &p [[buffer(8)]],\n"
        "    uint gid [[thread_position_in_grid]])\n"
        "{\n"
        "    if (gid >= p.count) return;\n"
        "    uint rows = p.dirs * p.gates * p.H;\n"
        "    float sum = 0.0f;\n"
        "    if (p.grad == 0) {\n" // recurrent weights [dirs, gates * H, H]
        "        uint row = gid / p.H;\n"
        "        uint j = gid %% p.H;\n"
        "        uint from = row - row %% p.H + j;\n" // the same direction and gate's unit j
        "        for (uint s = 0; s < p.T * p.N; s++) sum += daR[s * rows + row] * u[s * rows + from];\n"
        "    } else if (p.grad == 1) {\n" // input weights [rows, X]
        "        uint row = gid / p.X;\n"
        "        uint i = gid %% p.X;\n"
        "        for (uint s = 0; s < p.T * p.N; s++) sum += da[s * rows + row] * x[s * p.X + i];\n"
        "    } else if (p.grad == 2) {\n"
        "        for (uint s = 0; s < p.T * p.N; s++) sum += da[s * rows + gid];\n"
        "    } else if (p.grad == 3) {\n" // peephole [dirs * 4 * H]
        "        uint dir = gid / (p.gates * p.H);\n"
        "        uint k = gid %% p.H;\n"
        "        uint g = (gid / p.H) %% p.gates;\n"
        "        for (uint s = 0; s < p.T * p.N; s++) {\n"
        "            uint at = s * p.dirs * p.H + dir * p.H + k;\n"
        "            sum += da[s * rows + gid] * (g == p.go ? cell[at] : cp[at]);\n"
        "        }\n"
        "    } else if (p.grad == 4) {\n" // secondary bias [dirs * H], only used with resetAfter
        "        uint dir = gid / p.H;\n"
        "        uint row = dir * p.gates * p.H + p.go * p.H + gid %% p.H;\n"
        "        if (p.resetAfter != 0)\n"
        "            for (uint s = 0; s < p.T * p.N; s++) sum += daR[s * rows + row];\n"
        "    } else {\n" // source [T, N, X]
        "        uint s = gid / p.X;\n"
        "        uint i = gid %% p.X;\n"
        "        if (p.hasWeights != 0)\n"
        "            for (uint row = 0; row < rows; row++) sum += da[s * rows + row] * W[row * p.X + i];\n"
        "        else\n"
        "            sum = da[s * rows + i];\n"
        "    }\n"
        "    out[gid] = sum;\n"
        "}\n");
    return MPSGraphMSLFinish(&t);
}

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

// MSL generators for the Fourier transform, sparse tensor and RNN operations. Plain C, like
// MPSGraphMSL.h; the parameter structs are shared with the Objective-C side and the kernels.

#ifndef MPSGraphFlowMSL_h
#define MPSGraphFlowMSL_h

#include "MPSGraphMSL.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- Fourier transform ----

// One pass of a discrete Fourier transform along one axis. With S the number of elements after
// that axis, output element gid is at position mu = (gid / S) % outAxis of line (gid / S) /
// outAxis; the input line has inAxis elements. length is the transform length; input positions at
// and beyond inAxis are the conjugates of position length - nu (Hermitian-to-real).
typedef struct MPSGraphDFTParams {
    uint32_t count;
    uint32_t stride; // S
    uint32_t inAxis;
    uint32_t outAxis;
    uint32_t length;
    int32_t sign; // of the exponent
    float scale;
} MPSGraphDFTParams;

// Input at buffer 0, output at 1, params at 2. A real input has imaginary part 0, a real output
// keeps the real part. Function name: mpsgraph_dft.
char *MPSGraphMSLDFT(uint32_t inputType, uint32_t outputType);

// ---- sparse ----

typedef struct MPSGraphSparseParams {
    uint32_t storage; // MPSGraphSparseStorageType
    uint32_t rows;
    uint32_t columns;
    uint32_t values; // number of stored values
} MPSGraphSparseParams;

// Adds the stored values into a zeroed dense matrix (one thread). Values at buffer 0, the two index
// tensors as int32 at 1 and 2, the dense output at 3, params at 4. Function name:
// mpsgraph_sparse_scatter.
char *MPSGraphMSLSparseScatter(uint32_t dataType);

// ---- recurrent networks ----

// A gate's activation, numbered as MPSGraphRNNActivation.
enum {
    MPSGraphRNNKindSimple = 0,
    MPSGraphRNNKindLSTM = 1,
    MPSGraphRNNKindGRU = 2,
};

// All operands of the RNN kernels are float32. The source has shape [T, N, X]; weights have one
// row per (direction, gate, unit), so a row index is dir * G * H + gate * H + unit.
typedef struct MPSGraphRNNParams {
    uint32_t T, N, H;
    uint32_t X;          // width of the source
    uint32_t dirs, dir;
    uint32_t gates;      // G
    uint32_t kind;
    uint32_t step;       // processing step: 0 is the first
    uint32_t t;          // its time index
    uint32_t previous;   // time index of the step processed before (step > 0)
    uint32_t hasWeights; // input weights W given, else the source holds the gate inputs itself
    uint32_t activation[4]; // per gate, in weight order
    uint32_t outputActivation; // LSTM's g
    uint32_t gi, gf, gz, go, gr; // gate indices in weight order
    uint32_t flipZ;
    uint32_t resetAfter;
    uint32_t grad;       // weight gradient kind (MPSGraphRNNGrad...)
    uint32_t count;      // number of elements of a weight gradient
} MPSGraphRNNParams;

// Forward: threads N * H, one time step per dispatch (GRU: stage 0 for the update and reset gates,
// stage 1 for the candidate and the state).
// Buffers: 0 source, 1 R, 2 W, 3 bias, 4 peephole, 5 secondary bias, 6 initial state,
// 7 initial cell, 8 mask, 9 state, 10 cell, 11 training state, 12 params.
// Function names: mpsgraph_rnn_forward0, mpsgraph_rnn_forward1.
char *MPSGraphMSLRNNForward(void);

// Backward, per time step in reverse processing order: stage 1 (threads N * H), stage 2 (GRU
// without resetAfter only), stage 3 (threads N * H, the state gradient carried to the step before).
// Buffers: 0 R, 1 peephole, 2 secondary bias, 3 initial state, 4 initial cell, 5 mask,
// 6 training state, 7 state (GRU) or cell (LSTM) output of the forward pass, 8 source gradient,
// 9 carried state gradient, 10 carried cell gradient, 11 direct state gradient, 12 gate
// gradients, 13 recurrent gate gradients, 14 recurrent gate inputs, 15 previous cell, 16 params.
// Function names: mpsgraph_rnn_backward1, ..2, ..3.
char *MPSGraphMSLRNNBackward(void);

enum {
    MPSGraphRNNGradRecurrent = 0,
    MPSGraphRNNGradInput,
    MPSGraphRNNGradBias,
    MPSGraphRNNGradPeephole,
    MPSGraphRNNGradSecondaryBias,
    MPSGraphRNNGradSource,
};

// Sums the gradient of one operand over time and batch, one thread per element. Buffers: 0 gate
// gradients, 1 recurrent gate gradients, 2 recurrent gate inputs, 3 source, 4 W, 5 previous cell,
// 6 output, 7 params. Function name: mpsgraph_rnn_weights.
char *MPSGraphMSLRNNWeights(void);

#ifdef __cplusplus
}
#endif

#endif /* MPSGraphFlowMSL_h */

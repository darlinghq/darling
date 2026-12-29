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

// Kernel sources for the index, sort, linear algebra, random and quantization ops (MPSGraphIndexMSL.c,
// MPSGraphRandomMSL.c). Parameter structs hold 32-bit fields only and are shared with the MSL.

#ifndef MPSGraphIndexMSL_h
#define MPSGraphIndexMSL_h

#include "MPSGraphMSL.h"

#ifdef __cplusplus
extern "C" {
#endif

// ---- gather ----

// mpsgraph_gather: src at 0, indices at 1, out at 2, params at 3. Elements are copied bit for bit
// (elementSize 1, 2, 4 or 8); indices that are out of range give 0.
typedef enum MPSGraphGatherKind {
    MPSGraphGatherAxis = 0,
    MPSGraphGatherND,
    MPSGraphGatherAlongAxis,
} MPSGraphGatherKind;

typedef struct MPSGraphGatherParams {
    uint32_t count;
    uint32_t inner;      // elements in a slice copied as one
    uint32_t indexCount; // indices per batch (axis); index tuples per batch (ND); length of out along the axis (alongAxis)
    uint32_t length;     // length of the source along the axis (axis, alongAxis); elements of one batch in slices (ND)
    uint32_t outerPerBatch; // (axis) source outer slices per batch
    uint32_t depth;         // (ND) indices per tuple
    uint32_t dims[MPSGRAPH_MAX_RANK]; // (ND) source dimensions the tuple indexes
} MPSGraphGatherParams;

char *MPSGraphMSLGather(MPSGraphGatherKind kind, size_t elementSize, uint32_t indexType);

// ---- scatter ----

// MPSGraphScatterMode values.
enum { MPSGraphScatterAdd, MPSGraphScatterSub, MPSGraphScatterMul, MPSGraphScatterDiv,
       MPSGraphScatterMin, MPSGraphScatterMax, MPSGraphScatterSet, MPSGraphScatterModeCount };

// Destination at 0, updates at 1, indices at 2, params at 3. One thread
// owns one position of the innermost slice and applies the updates in order, so collisions are
// deterministic. Function names: mpsgraph_scatter_nd and mpsgraph_scatter_axis.
typedef struct MPSGraphScatterParams {
    uint32_t count;       // threads
    uint32_t inner;       // slice length
    uint32_t updateCount; // index tuples in all (nd); indices along the axis (axis)
    uint32_t tuplesPerBatch;
    uint32_t regionCount; // slices in one batch of the destination (nd)
    uint32_t length;      // destination length along the axis (axis)
    uint32_t depth;       // indices per tuple (nd)
    uint32_t perElement;  // (axis) indices have the shape of the updates
    uint32_t dims[MPSGRAPH_MAX_RANK];
} MPSGraphScatterParams;

char *MPSGraphMSLScatter(int nd, uint32_t dataType, unsigned mode, uint32_t indexType);
// mpsgraph_fill: out at 0, params (uint count) at 1; fills with the scatter identity of mode.
char *MPSGraphMSLScatterFill(uint32_t dataType, unsigned mode);
// ---- sort / topK ----

typedef struct MPSGraphSortParams {
    uint32_t count;
    uint32_t length;  // line length of the source
    uint32_t inner;   // stride of a line
    uint32_t width;   // merge pass run width, 0 writes the identity permutation
    uint32_t descending;
    uint32_t outLength; // line length of the output (mpsgraph_sort_take, mpsgraph_topk_gradient: k)
    uint32_t indices;   // (take) write positions instead of values
} MPSGraphSortParams;

// mpsgraph_sort: values at 0, permutation in at 1, permutation out at 2, params at 3. A stable
// merge pass; NaN orders above every number.
char *MPSGraphMSLSort(uint32_t dataType);
// mpsgraph_sort_take: values at 0, sorted permutation at 1, out at 2, params at 3.
char *MPSGraphMSLSortTake(size_t elementSize);
// mpsgraph_topk_gradient: gradient at 0, sorted permutation at 1, out at 2, params at 3; one thread
// per line.
char *MPSGraphMSLTopKGradient(size_t elementSize);

// ---- cumulative ----

enum { MPSGraphCumulativeSum, MPSGraphCumulativeProduct, MPSGraphCumulativeMin, MPSGraphCumulativeMax,
       MPSGraphCumulativeCount };

typedef struct MPSGraphCumulativeParams {
    uint32_t count; // lines
    uint32_t length;
    uint32_t inner;
    uint32_t exclusive;
    uint32_t reverse;
} MPSGraphCumulativeParams;

// mpsgraph_cumulative: in at 0, out at 1, params at 2.
char *MPSGraphMSLCumulative(unsigned op, uint32_t dataType);

// ---- bandPart, oneHot, inverse ----

typedef struct MPSGraphBandParams {
    uint32_t count;
    uint32_t rows;
    uint32_t columns;
} MPSGraphBandParams;

// mpsgraph_band: in at 0, numLower at 1, numUpper at 2 (int32 or int64 scalars), out at 3, params at 4.
char *MPSGraphMSLBand(size_t elementSize, uint32_t boundType);

typedef struct MPSGraphOneHotParams {
    uint32_t count;
    uint32_t depth;
    uint32_t inner;
} MPSGraphOneHotParams;

// mpsgraph_onehot: indices at 0, on value at 1, off value at 2, out at 3, params at 4.
char *MPSGraphMSLOneHot(size_t elementSize, uint32_t indexType);

typedef struct MPSGraphInverseParams {
    uint32_t count; // matrices
    uint32_t n;
} MPSGraphInverseParams;

// mpsgraph_inverse: in at 0, out at 1, scratch (float, 2 n n per matrix) at 2, params at 3.
// Gauss-Jordan elimination with partial pivoting, one thread per matrix.
char *MPSGraphMSLInverse(uint32_t dataType);

// ---- random ----

// The state of the Philox 4x32 counter-based generator as 32-bit words: the 128-bit counter, low
// word first, the 64-bit key, and words the generator only carries over. The first
// MPSGRAPH_PHILOX_USED are read.
//
// QUIRK: a state tensor the framework makes has seven words, and a state given to a draw may have
// more or fewer than that (the next state keeps its size; we need the six the generator reads).
// Evidence: black-box observation on macOS 27.3 arm64 (tier 2). Which values the words hold there
// is not replicated. Test: test_quirk_random_state_has_seven_words.
#define MPSGRAPH_PHILOX_WORDS 7
#define MPSGRAPH_PHILOX_USED 6

typedef enum MPSGraphRandomKind {
    MPSGraphRandomUniform = 0,
    MPSGraphRandomNormalInverseCDF,
    MPSGraphRandomNormalBoxMuller,
    MPSGraphRandomTruncatedNormal,
    MPSGraphRandomDropout,
    MPSGraphRandomKindCount,
} MPSGraphRandomKind;

typedef struct MPSGraphRandomParams {
    uint32_t count;
    float minimum;
    float maximum;
    float mean;
    float deviation;
    int32_t minimumInteger;
    int32_t maximumInteger;
    uint32_t stateWords; // size of the state tensor
} MPSGraphRandomParams;

// mpsgraph_random: state at 0, out at 1, next state at 2, params at 3. Dropout (elementSize bytes
// per element, outputType unused) instead takes the input at 3, the rate (float) at 4, params at 5.
char *MPSGraphMSLRandom(MPSGraphRandomKind kind, uint32_t outputType, size_t elementSize);

// ---- quantization ----

typedef struct MPSGraphQuantizeParams {
    uint32_t count;
    uint32_t blockwise; // 0: scale index is (gid / inner) % length; 1: blocks of the last dimension
    uint32_t inner;
    uint32_t length;    // number of scales along the axis, or the length of the last dimension
    uint32_t block;
    uint32_t zeroPointScalar;
} MPSGraphQuantizeParams;

// mpsgraph_quantize: in at 0, scale at 1, zero point at 2, out at 3, params at 4. For quantize the
// zero point has the output type, for dequantize the input type.
char *MPSGraphMSLQuantize(int dequantize, uint32_t inputType, uint32_t scaleType, uint32_t outputType);

#ifdef __cplusplus
}
#endif

#endif /* MPSGraphIndexMSL_h */

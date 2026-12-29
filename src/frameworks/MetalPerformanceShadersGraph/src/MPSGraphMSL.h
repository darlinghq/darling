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

// Metal Shading Language sources for MPSGraph's kernels.
//
// This layer is plain C so it builds without Foundation or Metal: the generators can be compiled on
// any host and their output fed to an MSL compiler, independently of the Objective-C side that
// encodes the kernels. Every generator returns a malloc'd NUL-terminated string (free() it), or
// NULL when the kernel is not defined for the requested data types.
//
// The parameter structs below are passed to the kernels with setBytes; each generated source
// declares a struct with the same layout (32-bit fields, no padding).

#ifndef MPSGraphMSL_h
#define MPSGraphMSL_h

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MPSGRAPH_MAX_RANK 16

// MPSDataType values, repeated here so this layer does not need the Objective-C headers.
enum {
    MPSGraphDTFloatBit = 0x10000000,
    MPSGraphDTComplexBit = 0x01000000,
    MPSGraphDTSignedBit = 0x20000000,
    MPSGraphDTNormalizedBit = 0x40000000,
    MPSGraphDTAlternateBit = 0x80000000u,
    MPSGraphDTFloat32 = MPSGraphDTFloatBit | 32,
    MPSGraphDTFloat16 = MPSGraphDTFloatBit | 16,
    MPSGraphDTBFloat16 = MPSGraphDTAlternateBit | MPSGraphDTFloatBit | 16,
    MPSGraphDTInt8 = MPSGraphDTSignedBit | 8,
    MPSGraphDTInt16 = MPSGraphDTSignedBit | 16,
    MPSGraphDTInt32 = MPSGraphDTSignedBit | 32,
    MPSGraphDTInt64 = MPSGraphDTSignedBit | 64,
    MPSGraphDTUInt8 = 8,
    MPSGraphDTUInt16 = 16,
    MPSGraphDTUInt32 = 32,
    MPSGraphDTUInt64 = 64,
    MPSGraphDTBool = MPSGraphDTAlternateBit | 8,
    // complex types are only stored (copies, FFT): no arithmetic kernel is defined for them
    MPSGraphDTComplexFloat32 = MPSGraphDTFloatBit | MPSGraphDTComplexBit | 64,
    MPSGraphDTComplexFloat16 = MPSGraphDTFloatBit | MPSGraphDTComplexBit | 32,
};

typedef enum MPSGraphTypeClass {
    MPSGraphTypeClassUnsupported = 0,
    MPSGraphTypeClassFloat,
    MPSGraphTypeClassSigned,
    MPSGraphTypeClassUnsigned,
    MPSGraphTypeClassBool,
} MPSGraphTypeClass;

// The class of a data type that kernels can compute with; unsupported for complex, sub-byte and
// normalised types.
MPSGraphTypeClass MPSGraphTypeClassOf(uint32_t dataType);
// The MSL type an element is stored as in a buffer (bool is stored as one uchar, 0 or 1).
const char *MPSGraphMSLStorageType(uint32_t dataType);
// The MSL type arithmetic on an element is done in: float for every floating-point type, int for
// integers of up to 32 bits (uint for unsigned 32-bit), the 64-bit type for 64-bit integers, bool.
const char *MPSGraphMSLComputeType(uint32_t dataType);
// Bytes per stored element, 0 for a type kernels cannot store.
size_t MPSGraphElementSize(uint32_t dataType);

// ---- elementwise kernels (MPSGraphArithmeticOps and every other per-element op) ----

enum {
    MPSGraphResultSame = 0, // the data type of the type-source input
    MPSGraphResultBool = 1,
};

// An elementwise operation over one to three inputs that broadcast against each other. The
// expressions name the inputs a, b and c, already converted to the compute type C of the
// type-source input (inputs in boolInputs are converted to bool instead); the result is converted
// to the output data type. An expression is chosen by the class of the type-source input; NULL
// means the operation is not defined for that class.
typedef struct MPSGraphElementwiseOp {
    const char *name;
    uint8_t arity;
    uint8_t result;
    uint8_t typeSource;
    uint8_t boolInputs;
    const char *floatExpr;
    const char *signedExpr;
    const char *unsignedExpr;
    const char *boolExpr;
} MPSGraphElementwiseOp;

typedef struct MPSGraphElementwiseParams {
    uint32_t count;
    uint32_t rank;
    uint32_t shape[MPSGRAPH_MAX_RANK];
    uint32_t stride0[MPSGRAPH_MAX_RANK];
    uint32_t stride1[MPSGRAPH_MAX_RANK];
    uint32_t stride2[MPSGRAPH_MAX_RANK];
} MPSGraphElementwiseParams;

// Inputs are bound at buffer indices 0..arity-1, the output at arity, the params after it.
// Function name: mpsgraph_elementwise.
const char *MPSGraphElementwiseExpression(const MPSGraphElementwiseOp *op, uint32_t typeSourceType);
char *MPSGraphMSLElementwise(const MPSGraphElementwiseOp *op, const uint32_t *inputTypes, uint32_t outputType);

// The elementwise operations of MPSGraphArithmeticOps, terminated by an entry with a NULL name.
extern const MPSGraphElementwiseOp MPSGraphArithmeticElementwiseOps[];

// The elementwise operations of MPSGraphActivationOps, terminated by an entry with a NULL name.
extern const MPSGraphElementwiseOp MPSGraphActivationElementwiseOps[];

// ---- strided copy (shape ops, casts, copying results) ----

// dst[dstOffset + sum(c[d] * dstStride[d])] = src[srcOffset + sum((c[d] mod srcMod[d]) * srcStride[d])]
// for every coordinate c in shape, converting the element type. srcMod[d] == 0 means no modulo.
typedef struct MPSGraphCopyParams {
    uint32_t count;
    uint32_t rank;
    int32_t srcOffset;
    int32_t dstOffset;
    uint32_t shape[MPSGRAPH_MAX_RANK];
    int32_t srcStride[MPSGRAPH_MAX_RANK];
    uint32_t srcMod[MPSGRAPH_MAX_RANK];
    int32_t dstStride[MPSGRAPH_MAX_RANK];
} MPSGraphCopyParams;

// Source at buffer 0, destination at 1, params at 2. Function name: mpsgraph_copy.
char *MPSGraphMSLCopy(uint32_t srcType, uint32_t dstType);

// ---- coordinate (iota) ----

typedef struct MPSGraphCoordinateParams {
    uint32_t count;
    uint32_t rank;
    uint32_t axis;
    uint32_t shape[MPSGRAPH_MAX_RANK];
} MPSGraphCoordinateParams;

// Output at buffer 0, params at 1. Function name: mpsgraph_coordinate.
char *MPSGraphMSLCoordinate(uint32_t outputType);

// ---- reductions (MPSGraphReductionOps) ----

typedef enum MPSGraphReduceOp {
    MPSGraphReduceSum = 0,
    MPSGraphReduceProduct,
    MPSGraphReduceMax,
    MPSGraphReduceMin,
    MPSGraphReduceMaxPropagateNaN,
    MPSGraphReduceMinPropagateNaN,
    MPSGraphReduceArgMax,
    MPSGraphReduceArgMin,
    MPSGraphReduceAnd,
    MPSGraphReduceOr,
    MPSGraphReduceOpCount,
} MPSGraphReduceOp;

// The output has the input's shape with every reduced dimension set to 1 (outShape); inStride
// holds the input's strides for those coordinates, redShape/redStride the lengths and input
// strides of the reduced dimensions alone.
typedef struct MPSGraphReduceParams {
    uint32_t outCount;
    uint32_t rank;
    uint32_t redCount;
    uint32_t redRank;
    uint32_t outShape[MPSGRAPH_MAX_RANK];
    uint32_t inStride[MPSGRAPH_MAX_RANK];
    uint32_t redShape[MPSGRAPH_MAX_RANK];
    uint32_t redStride[MPSGRAPH_MAX_RANK];
} MPSGraphReduceParams;

// Input at buffer 0, output at 1, params at 2. Function name: mpsgraph_reduce.
char *MPSGraphMSLReduce(MPSGraphReduceOp op, uint32_t inputType, uint32_t outputType);

// ---- matrix multiplication (MPSGraphMatrixMultiplicationOps) ----

// out[batch, m, n] = sum over k of a[batch, m, k] * b[batch, k, n]; a and b are packed with row
// lengths K and N, and their batch strides (in elements) are 0 along broadcast dimensions.
typedef struct MPSGraphMatMulParams {
    uint32_t count;
    uint32_t M;
    uint32_t N;
    uint32_t K;
    uint32_t batchRank;
    uint32_t batchShape[MPSGRAPH_MAX_RANK];
    uint32_t aBatchStride[MPSGRAPH_MAX_RANK];
    uint32_t bBatchStride[MPSGRAPH_MAX_RANK];
} MPSGraphMatMulParams;

// a at buffer 0, b at 1, output at 2, params at 3. Function name: mpsgraph_matmul.
char *MPSGraphMSLMatMul(uint32_t aType, uint32_t bType, uint32_t outputType);

#ifdef __cplusplus
}
#endif

#endif /* MPSGraphMSL_h */

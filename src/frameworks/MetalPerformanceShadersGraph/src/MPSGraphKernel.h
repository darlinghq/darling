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

// How operations are implemented: the kernel registry.
//
// Every operation in a graph is an MPSGraphOperation that names a kernel. A kernel is a row in a
// table: its name, an inference function that gives the data types and shapes of the outputs from
// those of the inputs, and either an encode function that records the work into a Metal command
// buffer or a provide function that hands out a buffer the operation owns (constants, variables).
// Each op category (MPSGraphArithmeticOps.m, MPSGraphReductionOps.m, ...) defines its kernels in
// its own file and registers its table from a constructor with MPSGRAPH_REGISTER_KERNELS, so a new
// category is a new file (plus its CMake entry) and never a change to the execution engine.
//
// Inference runs twice: when the graph is built, with whatever is known then (dimensions may be -1,
// a rank may be -1), so that MPSGraphTensor.shape and .dataType are set; and when the graph runs,
// with every shape known, right before the operation is encoded.

#ifndef MPSGraphKernel_h
#define MPSGraphKernel_h

#import "MPSGraphInternal.h"
#import <Metal/Metal.h>
#include "MPSGraphMSL.h"

// internal declarations: the framework itself needs no availability checks
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"

NS_ASSUME_NONNULL_BEGIN

@class MPSGraphEncoder;

// The type of a tensor: data type, rank (-1 when unknown) and dimensions (-1 when unknown),
// outermost first. hostData points to the elements (packed, row-major) when they are known before
// the operation runs: constants, fed tensors and outputs of kernels flagged MPSGraphKernelHostOutputs.
// Kernels whose output shape depends on an input's values (reshape to a shape tensor, ...) use it.
typedef struct MPSGraphTypeInfo {
    MPSDataType dataType;
    int32_t rank;
    int64_t shape[MPSGRAPH_MAX_RANK];
    const void * _Nullable hostData;
} MPSGraphTypeInfo;

// A tensor's value while a graph runs: its type (every dimension known) and where its packed,
// row-major elements are.
typedef struct MPSGraphValue {
    MPSGraphTypeInfo type;
    id<MTLBuffer> _Nullable buffer;
    NSUInteger offset;
} MPSGraphValue;

// The output types an inference function appends to.
typedef struct MPSGraphTypeList MPSGraphTypeList;

typedef BOOL (*MPSGraphInferFunction)(MPSGraphOperation *op,
                                      const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                                      MPSGraphTypeList *outputs, NSError **error);
// Records the operation. Output buffers are allocated by the engine, packed, for the types that
// inference gave.
typedef BOOL (*MPSGraphEncodeFunction)(MPSGraphEncoder *encoder, MPSGraphOperation *op,
                                       const MPSGraphValue *inputs, NSUInteger inputCount,
                                       const MPSGraphValue *outputs, NSUInteger outputCount,
                                       NSError **error);
// Supplies the buffer of output 0 (output->type is already set). *hostReady says whether the
// buffer's contents are the value now, before the command buffer runs.
typedef BOOL (*MPSGraphProvideFunction)(MPSGraphEncoder *encoder, MPSGraphOperation *op,
                                        MPSGraphValue *output, BOOL *hostReady, NSError **error);

typedef NS_OPTIONS(uint32_t, MPSGraphKernelFlags) {
    // Output 0 is input 0's storage seen with another shape or element type of the same size:
    // nothing is encoded (reshape, squeeze, expandDims, reinterpretCast, ...).
    MPSGraphKernelAliasesInput = 1u << 0,
    // encode writes the outputs on the CPU (into their shared buffers), so later inference sees
    // their elements in hostData.
    MPSGraphKernelHostOutputs = 1u << 1,
    // The operation changes state outside its outputs (assign); a run encodes it after every other
    // operation that does not depend on it.
    MPSGraphKernelSideEffect = 1u << 2,
    // The operation has no implementation of its own: its tensor must be fed (placeholder).
    MPSGraphKernelMustBeFed = 1u << 3,
    // The outputs' shapes are only known once the operation has run (control flow, calls): the
    // engine allocates nothing and encode fills in each output's type and buffer itself.
    MPSGraphKernelDynamicOutputs = 1u << 4,
};

// Automatic differentiation: adds to the graph the operations that turn the gradients of an
// operation's outputs (one entry per output, NSNull where nothing depends on that output) into the
// gradients of its inputs (one entry per input, NSNull for an input the outputs do not depend on).
// Gradients have the shape and data type of their tensor. nil with *error set on failure.
typedef NSArray * _Nullable (*MPSGraphGradientFunction)(MPSGraph *graph, MPSGraphOperation *op,
                                                        NSArray *outputGradients, NSError **error);

typedef struct MPSGraphKernel {
    const char *name;
    MPSGraphKernelFlags flags;
    MPSGraphInferFunction infer;
    MPSGraphEncodeFunction _Nullable encode;
    MPSGraphProvideFunction _Nullable provide;
    // Kernel-specific data, e.g. the MPSGraphElementwiseOp a shared elementwise kernel computes.
    const void * _Nullable data;
    // Optional; the operations of the other categories are differentiated by
    // MPSGraphAutomaticDifferentiation.m itself.
    MPSGraphGradientFunction _Nullable gradient;
} MPSGraphKernel;

// Registers kernels; the table must stay valid for the life of the process. A name registered
// twice keeps its first entry.
__attribute__((visibility("hidden")))
void MPSGraphRegisterKernels(const MPSGraphKernel *kernels, NSUInteger count);
__attribute__((visibility("hidden")))
const MPSGraphKernel * _Nullable MPSGraphFindKernel(const char *name);

#define MPSGRAPH_REGISTER_KERNELS(table) \
    __attribute__((constructor)) static void MPSGraphRegister_##table(void) \
    { \
        MPSGraphRegisterKernels(table, sizeof(table) / sizeof(table[0])); \
    }

// Registers one kernel per entry of an MPSGraphElementwiseOp table (terminated by a NULL name),
// named after the entry, inferring broadcast shapes and encoding the generated elementwise kernel.
// Op categories made of per-element formulas (activations, ...) only need such a table.
__attribute__((visibility("hidden")))
void MPSGraphRegisterElementwiseOps(const MPSGraphElementwiseOp *ops);

// ---- building graphs ----

@interface MPSGraphOperation (MPSGraphKernel)
- (instancetype)_initWithGraph:(MPSGraph *)graph
                        kernel:(const MPSGraphKernel * _Nullable)kernel
                        inputs:(NSArray<MPSGraphTensor *> *)inputs
                    attributes:(NSDictionary * _Nullable)attributes
                          name:(NSString * _Nullable)name;
- (void)_setOutputTensors:(NSArray<MPSGraphTensor *> *)outputs;
@end

@interface MPSGraph (MPSGraphKernel)
// The general form: the operation is an instance of cls (MPSGraphOperation or a subclass).
- (MPSGraphOperation *)_addOperationOfClass:(Class)cls
                                     kernel:(const char *)kernelName
                                     inputs:(NSArray<MPSGraphTensor *> *)inputs
                                 attributes:(NSDictionary * _Nullable)attributes
                                       name:(NSString * _Nullable)name;
// Adds an operation running the named kernel on the inputs, infers its outputs and returns it. If
// inference fails the error is logged and the operation gets no outputs (the run reports it).
- (MPSGraphOperation *)_addOperationWithKernel:(const char *)kernelName
                                        inputs:(NSArray<MPSGraphTensor *> *)inputs
                                    attributes:(NSDictionary * _Nullable)attributes
                                          name:(NSString * _Nullable)name;
// The same, for operations with one output; returns it (a tensor of invalid type when inference
// failed, so that building can go on and the run reports the error).
- (MPSGraphTensor *)_tensorWithKernel:(const char *)kernelName
                               inputs:(NSArray<MPSGraphTensor *> *)inputs
                           attributes:(NSDictionary * _Nullable)attributes
                                 name:(NSString * _Nullable)name;
@end

// Runs the operation's inference; outputs receives an array of MPSGraphTypeInfo.
__attribute__((visibility("hidden"))) BOOL MPSGraphInferOperation(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs,
                                                                   NSUInteger inputCount, NSMutableData *outputs,
                                                                   NSError **error);
// Gives an operation whose inference failed one output of invalid type and returns it.
__attribute__((visibility("hidden"))) MPSGraphTensor *MPSGraphInvalidOutput(MPSGraphOperation *op);

// The attributes the operation was built with (axes, shapes, constant data, ...), and its mutable
// per-operation state (buffers of constants and variables, per device).
__attribute__((visibility("hidden"))) NSDictionary *MPSGraphOperationAttributes(MPSGraphOperation *op);
__attribute__((visibility("hidden"))) NSMutableDictionary *MPSGraphOperationState(MPSGraphOperation *op);
__attribute__((visibility("hidden"))) const MPSGraphKernel * _Nullable MPSGraphOperationKernel(MPSGraphOperation *op);

// ---- inference helpers ----

__attribute__((visibility("hidden"))) void MPSGraphTypeListAppend(MPSGraphTypeList *list, const MPSGraphTypeInfo *type);
__attribute__((visibility("hidden"))) MPSGraphTypeInfo MPSGraphTypeMake(MPSDataType dataType, int32_t rank, const int64_t * _Nullable shape);
__attribute__((visibility("hidden"))) MPSGraphTypeInfo MPSGraphTypeFromShape(MPSDataType dataType, MPSShape * _Nullable shape);
__attribute__((visibility("hidden"))) MPSShape * _Nullable MPSGraphShapeFromType(const MPSGraphTypeInfo *type);
// Element count, or -1 when a dimension or the rank is unknown.
__attribute__((visibility("hidden"))) int64_t MPSGraphTypeElementCount(const MPSGraphTypeInfo *type);
// NumPy broadcasting of two shapes (trailing dimensions aligned; equal, or one of them 1).
__attribute__((visibility("hidden"))) BOOL MPSGraphBroadcastShapes(const MPSGraphTypeInfo *a, const MPSGraphTypeInfo *b,
                                                                    MPSGraphTypeInfo *result, NSError **error);
// Turns a possibly negative axis into 0..rank-1.
__attribute__((visibility("hidden"))) BOOL MPSGraphNormalizeAxis(NSInteger axis, int32_t rank, int32_t *outAxis, NSError **error);
__attribute__((visibility("hidden"))) NSError *MPSGraphMakeError(NSString *format, ...) NS_FORMAT_FUNCTION(1, 2);
// Reads integers from a hostData of an integer or float type (shape tensors, axes tensors).
__attribute__((visibility("hidden"))) BOOL MPSGraphReadHostIntegers(const MPSGraphTypeInfo *type, int64_t *values,
                                                                     NSUInteger capacity, NSUInteger *count, NSError **error);

// ---- encoding ----

typedef struct MPSGraphBinding {
    id<MTLBuffer> _Nullable buffer;
    NSUInteger offset;
} MPSGraphBinding;

__attribute__((visibility("hidden")))
@interface MPSGraphEncoder : NSObject
{
@private
    id<MTLDevice> _device;
    id<MTLCommandBuffer> _commandBuffer;
    id<MTLComputeCommandEncoder> _computeEncoder;
    NSMutableArray *_retainedObjects;
    BOOL _ownsCommandBuffer;
    id _runContext; // not retained: the run owns both
}
- (instancetype)initWithDevice:(id<MTLDevice>)device commandBuffer:(id<MTLCommandBuffer>)commandBuffer;
- (id<MTLDevice>)device;
// The command buffer, with no compute encoder open, for kernels that encode their own passes
// (MPS kernels, blits).
- (id<MTLCommandBuffer>)commandBuffer;
- (nullable id<MTLComputeCommandEncoder>)computeEncoder;
- (void)endEncoding;
// A shared buffer for this run; the encoder keeps it alive until the run's results are released.
- (nullable id<MTLBuffer>)bufferWithLength:(NSUInteger)length;
- (void)retainUntilCompleted:(id)object;
- (NSArray *)retainedObjects;
// Set when the run made the command buffer itself, so that it may commit it and take another.
- (void)setOwnsCommandBuffer:(BOOL)owns;
- (id<MTLCommandBuffer>)currentCommandBuffer;
// Submits what has been encoded, waits for it and goes on in a new command buffer, so that the CPU
// can read results (predicates, loop bounds). Needs a command buffer the run owns, or an
// MPSCommandBuffer.
- (BOOL)commitAndWait:(NSError **)error;
- (void)setRunContext:(nullable id)context;
- (nullable id)runContext;
@end

// Compiles (once per device and source) and dispatches a 1-D kernel: bindings at buffer indices
// 0..bindingCount-1, the params (if any) right after them, one thread per index below threads.
// The source is the malloc'd string from an MPSGraphMSL generator; it is freed here. NULL means
// the generator refused the data types, which is reported as an error naming the function.
__attribute__((visibility("hidden")))
BOOL MPSGraphEncoderDispatch(MPSGraphEncoder *encoder, char * _Nullable source, const char *function,
                             const MPSGraphBinding *bindings, NSUInteger bindingCount,
                             const void * _Nullable params, size_t paramsSize, NSUInteger threads,
                             NSError **error);

// Copies src into dst through the strided copy kernel, converting the element type.
__attribute__((visibility("hidden")))
BOOL MPSGraphEncodeStridedCopy(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst,
                               const MPSGraphCopyParams *params, NSError **error);
// Copies all elements of src into dst in order (same element count), converting the element type.
__attribute__((visibility("hidden")))
BOOL MPSGraphEncodeContiguousCopy(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst,
                                  NSError **error);
// Fills params with packed row-major strides of type (for copy kernels), returns the element count.
__attribute__((visibility("hidden")))
uint64_t MPSGraphPackedStrides(const MPSGraphTypeInfo *type, int64_t strides[MPSGRAPH_MAX_RANK]);

NS_ASSUME_NONNULL_END

#pragma clang diagnostic pop

#endif /* MPSGraphKernel_h */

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

// The kernel registry, graph building, inference helpers and the encoder kernels encode with.

#import "MPSGraphKernel.h"
#import <MetalPerformanceShadersGraph/MPSGraphMemoryOps.h>
#import <MetalPerformanceShaders/MPSCommandBuffer.h>

#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

// ---- registry ----

static pthread_mutex_t gRegistryLock = PTHREAD_MUTEX_INITIALIZER;
static const MPSGraphKernel **gKernels;
static NSUInteger gKernelCount;
static NSUInteger gKernelCapacity;

void MPSGraphRegisterKernels(const MPSGraphKernel *kernels, NSUInteger count)
{
    pthread_mutex_lock(&gRegistryLock);
    for (NSUInteger i = 0; i < count; i++) {
        BOOL known = NO;
        for (NSUInteger j = 0; j < gKernelCount; j++) {
            if (strcmp(gKernels[j]->name, kernels[i].name) == 0) {
                known = YES;
                break;
            }
        }
        if (known)
            continue;
        if (gKernelCount == gKernelCapacity) {
            NSUInteger capacity = gKernelCapacity ? gKernelCapacity * 2 : 128;
            const MPSGraphKernel **grown = realloc(gKernels, capacity * sizeof(*gKernels));
            if (grown == NULL)
                break;
            gKernels = grown;
            gKernelCapacity = capacity;
        }
        gKernels[gKernelCount++] = &kernels[i];
    }
    pthread_mutex_unlock(&gRegistryLock);
}

const MPSGraphKernel *MPSGraphFindKernel(const char *name)
{
    const MPSGraphKernel *found = NULL;
    pthread_mutex_lock(&gRegistryLock);
    for (NSUInteger i = 0; i < gKernelCount; i++) {
        if (strcmp(gKernels[i]->name, name) == 0) {
            found = gKernels[i];
            break;
        }
    }
    pthread_mutex_unlock(&gRegistryLock);
    return found;
}

// ---- inference helpers ----

struct MPSGraphTypeList {
    NSMutableData *types;
};

void MPSGraphTypeListAppend(MPSGraphTypeList *list, const MPSGraphTypeInfo *type)
{
    [list->types appendBytes:type length:sizeof(*type)];
}

MPSGraphTypeInfo MPSGraphTypeMake(MPSDataType dataType, int32_t rank, const int64_t *shape)
{
    MPSGraphTypeInfo type;
    memset(&type, 0, sizeof(type));
    type.dataType = dataType;
    type.rank = rank;
    for (int32_t i = 0; i < rank && i < MPSGRAPH_MAX_RANK; i++)
        type.shape[i] = shape != NULL ? shape[i] : -1;
    return type;
}

MPSGraphTypeInfo MPSGraphTypeFromShape(MPSDataType dataType, MPSShape *shape)
{
    if (shape == nil || shape.count > MPSGRAPH_MAX_RANK)
        return MPSGraphTypeMake(dataType, -1, NULL);
    int64_t dims[MPSGRAPH_MAX_RANK];
    for (NSUInteger i = 0; i < shape.count; i++) {
        long long dim = [shape[i] longLongValue];
        dims[i] = dim < 0 ? -1 : dim;
    }
    return MPSGraphTypeMake(dataType, (int32_t)shape.count, dims);
}

MPSShape *MPSGraphShapeFromType(const MPSGraphTypeInfo *type)
{
    if (type->rank < 0)
        return nil;
    NSMutableArray<NSNumber *> *shape = [NSMutableArray arrayWithCapacity:(NSUInteger)type->rank];
    for (int32_t i = 0; i < type->rank; i++)
        [shape addObject:@(type->shape[i])];
    return [[shape copy] autorelease];
}

int64_t MPSGraphTypeElementCount(const MPSGraphTypeInfo *type)
{
    if (type->rank < 0)
        return -1;
    int64_t count = 1;
    for (int32_t i = 0; i < type->rank; i++) {
        if (type->shape[i] < 0)
            return -1;
        if (__builtin_mul_overflow(count, type->shape[i], &count))
            return -1;
    }
    return count;
}

NSError *MPSGraphMakeError(NSString *format, ...)
{
    va_list args;
    va_start(args, format);
    NSString *message = [[[NSString alloc] initWithFormat:format arguments:args] autorelease];
    va_end(args);
    return [NSError errorWithDomain:@"MPSGraphErrorDomain"
                               code:-1
                           userInfo:@{ NSLocalizedDescriptionKey: message }];
}

static BOOL fail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

BOOL MPSGraphBroadcastShapes(const MPSGraphTypeInfo *a, const MPSGraphTypeInfo *b,
                             MPSGraphTypeInfo *result, NSError **error)
{
    MPSDataType dataType = result->dataType;
    if (a->rank < 0 || b->rank < 0) {
        *result = MPSGraphTypeMake(dataType, -1, NULL);
        return YES;
    }
    int32_t rank = a->rank > b->rank ? a->rank : b->rank;
    int64_t dims[MPSGRAPH_MAX_RANK];
    for (int32_t i = 0; i < rank; i++) {
        int32_t ia = i - (rank - a->rank);
        int32_t ib = i - (rank - b->rank);
        int64_t da = ia >= 0 ? a->shape[ia] : 1;
        int64_t db = ib >= 0 ? b->shape[ib] : 1;
        if (da == db)
            dims[i] = da;
        else if (da == 1)
            dims[i] = db;
        else if (db == 1)
            dims[i] = da;
        else if (da < 0)
            dims[i] = db;
        else if (db < 0)
            dims[i] = da;
        else
            return fail(error, MPSGraphMakeError(@"shapes cannot be broadcast: dimension %d is %lld and %lld",
                                                 (int)i, (long long)da, (long long)db));
    }
    *result = MPSGraphTypeMake(dataType, rank, dims);
    return YES;
}

BOOL MPSGraphNormalizeAxis(NSInteger axis, int32_t rank, int32_t *outAxis, NSError **error)
{
    NSInteger normalized = axis < 0 ? axis + rank : axis;
    if (rank < 0 || normalized < 0 || normalized >= rank)
        return fail(error, MPSGraphMakeError(@"axis %ld is out of range for rank %d", (long)axis, (int)rank));
    *outAxis = (int32_t)normalized;
    return YES;
}

BOOL MPSGraphReadHostIntegers(const MPSGraphTypeInfo *type, int64_t *values, NSUInteger capacity,
                              NSUInteger *count, NSError **error)
{
    if (type->hostData == NULL)
        return fail(error, MPSGraphMakeError(@"the tensor's values must be known before the graph runs (a constant or a fed tensor)"));
    int64_t n = MPSGraphTypeElementCount(type);
    if (n < 0 || type->rank > 1 || (NSUInteger)n > capacity)
        return fail(error, MPSGraphMakeError(@"expected a rank-1 tensor of at most %lu values", (unsigned long)capacity));
    const void *p = type->hostData;
    for (int64_t i = 0; i < n; i++) {
        switch (type->dataType) {
            case MPSDataTypeInt32: values[i] = ((const int32_t *)p)[i]; break;
            case MPSDataTypeInt64: values[i] = ((const int64_t *)p)[i]; break;
            case MPSDataTypeInt16: values[i] = ((const int16_t *)p)[i]; break;
            case MPSDataTypeInt8: values[i] = ((const int8_t *)p)[i]; break;
            case MPSDataTypeUInt32: values[i] = ((const uint32_t *)p)[i]; break;
            case MPSDataTypeUInt64: values[i] = (int64_t)((const uint64_t *)p)[i]; break;
            case MPSDataTypeUInt16: values[i] = ((const uint16_t *)p)[i]; break;
            case MPSDataTypeUInt8: values[i] = ((const uint8_t *)p)[i]; break;
            case MPSDataTypeFloat32: values[i] = (int64_t)((const float *)p)[i]; break;
            default:
                return fail(error, MPSGraphMakeError(@"expected an integer tensor, got data type 0x%x", (unsigned)type->dataType));
        }
    }
    *count = (NSUInteger)n;
    return YES;
}

// ---- operations ----

@implementation MPSGraphOperation (MPSGraphKernel)

- (instancetype)_initWithGraph:(MPSGraph *)graph
                        kernel:(const MPSGraphKernel *)kernel
                        inputs:(NSArray<MPSGraphTensor *> *)inputs
                    attributes:(NSDictionary *)attributes
                          name:(NSString *)name
{
    self = [super init];
    if (self != nil) {
        // The graph owns its operations; an operation does not keep its graph alive.
        _graph = graph;
        _kernel = kernel;
        _inputTensors = [inputs copy];
        _outputTensors = [[NSArray alloc] init];
        _controlDependencies = [[NSArray alloc] init];
        _attributes = attributes != nil ? [attributes copy] : [[NSDictionary alloc] init];
        _state = [[NSMutableDictionary alloc] init];
        _name = [name copy];
    }
    return self;
}

- (void)_setOutputTensors:(NSArray<MPSGraphTensor *> *)outputs
{
    if (_outputTensors != outputs) {
        [_outputTensors release];
        _outputTensors = [outputs copy];
    }
}

- (NSDictionary *)_attributes
{
    return _attributes;
}

- (NSMutableDictionary *)_state
{
    return _state;
}

- (const MPSGraphKernel *)_kernel
{
    return (const MPSGraphKernel *)_kernel;
}

@end

NSDictionary *MPSGraphOperationAttributes(MPSGraphOperation *op)
{
    return [op _attributes];
}

NSMutableDictionary *MPSGraphOperationState(MPSGraphOperation *op)
{
    return [op _state];
}

const MPSGraphKernel *MPSGraphOperationKernel(MPSGraphOperation *op)
{
    return [op _kernel];
}

// The type a tensor has while the graph is built, with the elements of constants.
static MPSGraphTypeInfo buildTimeType(MPSGraphTensor *tensor)
{
    MPSGraphTypeInfo type = MPSGraphTypeFromShape(tensor.dataType, tensor.shape);
    const MPSGraphKernel *kernel = MPSGraphOperationKernel(tensor.operation);
    if (kernel != NULL && strcmp(kernel->name, "constant") == 0) {
        NSData *data = MPSGraphOperationAttributes(tensor.operation)[@"data"];
        type.hostData = data.bytes;
    }
    return type;
}

BOOL MPSGraphInferOperation(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                            NSMutableData *outputs, NSError **error)
{
    const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
    if (kernel == NULL || kernel->infer == NULL)
        return fail(error, MPSGraphMakeError(@"operation %@ has no implementation", op.name));
    MPSGraphTypeList list = { outputs };
    [outputs setLength:0];
    return kernel->infer(op, inputs, inputCount, &list, error);
}

@implementation MPSGraph (MPSGraphKernel)

- (MPSGraphOperation *)_addOperationOfClass:(Class)cls
                                     kernel:(const char *)kernelName
                                     inputs:(NSArray<MPSGraphTensor *> *)inputs
                                 attributes:(NSDictionary *)attributes
                                       name:(NSString *)name
{
    const MPSGraphKernel *kernel = MPSGraphFindKernel(kernelName);
    MPSGraphOperation *op = [[[cls alloc] _initWithGraph:self
                                                  kernel:kernel
                                                  inputs:inputs ?: @[]
                                              attributes:attributes
                                                    name:name] autorelease];
    @synchronized(self) {
        if (_operations == nil)
            _operations = [[NSMutableArray alloc] init];
        [_operations addObject:op];
    }

    NSUInteger count = inputs.count;
    MPSGraphTypeInfo *types = calloc(count ? count : 1, sizeof(MPSGraphTypeInfo));
    for (NSUInteger i = 0; i < count; i++)
        types[i] = buildTimeType(inputs[i]);
    NSMutableData *outputTypes = [NSMutableData data];
    NSError *error = nil;
    BOOL ok = kernel != NULL && MPSGraphInferOperation(op, types, count, outputTypes, &error);
    free(types);
    if (!ok) {
        // Building a graph has no error channel; the run reports the same error to its caller.
        NSLog(@"MPSGraph: cannot add %s operation %@: %@", kernelName, name ?: @"",
              kernel == NULL ? @"no such kernel" : error.localizedDescription);
        return op;
    }

    const MPSGraphTypeInfo *outTypes = outputTypes.bytes;
    NSUInteger outCount = outputTypes.length / sizeof(MPSGraphTypeInfo);
    NSMutableArray<MPSGraphTensor *> *outputs = [NSMutableArray arrayWithCapacity:outCount];
    for (NSUInteger i = 0; i < outCount; i++) {
        MPSGraphTensor *tensor = [[MPSGraphTensor alloc] _initWithShape:MPSGraphShapeFromType(&outTypes[i])
                                                               dataType:outTypes[i].dataType
                                                              operation:op];
        [outputs addObject:tensor];
        [tensor release];
    }
    [op _setOutputTensors:outputs];
    return op;
}

- (MPSGraphOperation *)_addOperationWithKernel:(const char *)kernelName
                                        inputs:(NSArray<MPSGraphTensor *> *)inputs
                                    attributes:(NSDictionary *)attributes
                                          name:(NSString *)name
{
    return [self _addOperationOfClass:[MPSGraphOperation class]
                               kernel:kernelName
                               inputs:inputs
                           attributes:attributes
                                 name:name];
}

- (MPSGraphTensor *)_tensorWithKernel:(const char *)kernelName
                               inputs:(NSArray<MPSGraphTensor *> *)inputs
                           attributes:(NSDictionary *)attributes
                                 name:(NSString *)name
{
    MPSGraphOperation *op = [self _addOperationWithKernel:kernelName inputs:inputs attributes:attributes name:name];
    NSArray<MPSGraphTensor *> *outputs = op.outputTensors;
    if (outputs.count > 0)
        return outputs[0];
    return MPSGraphInvalidOutput(op);
}

@end

// A placeholder for the output of an operation whose inference failed while building: a tensor of
// invalid type owned by the operation, so that the run finds the operation and reports its error.
MPSGraphTensor *MPSGraphInvalidOutput(MPSGraphOperation *op)
{
    MPSGraphTensor *tensor = [[[MPSGraphTensor alloc] _initWithShape:nil
                                                            dataType:MPSDataTypeInvalid
                                                           operation:op] autorelease];
    [op _setOutputTensors:@[ tensor ]];
    return tensor;
}

// ---- encoder ----

@implementation MPSGraphEncoder

- (instancetype)initWithDevice:(id<MTLDevice>)device commandBuffer:(id<MTLCommandBuffer>)commandBuffer
{
    self = [super init];
    if (self != nil) {
        _device = [(id)device retain];
        _commandBuffer = [(id)commandBuffer retain];
        _retainedObjects = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [(id)_computeEncoder release];
    [(id)_commandBuffer release];
    [(id)_device release];
    [_retainedObjects release];
    [super dealloc];
}

- (id<MTLDevice>)device
{
    return _device;
}

- (id<MTLCommandBuffer>)commandBuffer
{
    [self endEncoding];
    return _commandBuffer;
}

- (id<MTLComputeCommandEncoder>)computeEncoder
{
    if (_computeEncoder == nil)
        _computeEncoder = [(id)[_commandBuffer computeCommandEncoder] retain];
    return _computeEncoder;
}

- (void)endEncoding
{
    if (_computeEncoder != nil) {
        [_computeEncoder endEncoding];
        [(id)_computeEncoder release];
        _computeEncoder = nil;
    }
}

- (id<MTLBuffer>)bufferWithLength:(NSUInteger)length
{
    id<MTLBuffer> buffer = [_device newBufferWithLength:length ? length : 1 options:MTLResourceStorageModeShared];
    if (buffer != nil) {
        [_retainedObjects addObject:buffer];
        [(id)buffer release];
    }
    return buffer;
}

- (void)retainUntilCompleted:(id)object
{
    if (object != nil)
        [_retainedObjects addObject:object];
}

- (NSArray *)retainedObjects
{
    return _retainedObjects;
}

- (void)setOwnsCommandBuffer:(BOOL)owns
{
    _ownsCommandBuffer = owns;
}

- (id<MTLCommandBuffer>)currentCommandBuffer
{
    return _commandBuffer;
}

- (BOOL)commitAndWait:(NSError **)error
{
    [self endEncoding];
    id<MTLCommandBuffer> submitted = nil;
    if ([(id)_commandBuffer respondsToSelector:@selector(commitAndContinue)]) {
        MPSCommandBuffer *wrapper = (MPSCommandBuffer *)_commandBuffer;
        submitted = [[(id)wrapper.commandBuffer retain] autorelease];
        [wrapper commitAndContinue];
        if (wrapper.commandBuffer == submitted)
            return fail(error, MPSGraphMakeError(@"the command queue gave no command buffer to continue with"));
    } else if (_ownsCommandBuffer) {
        id<MTLCommandBuffer> next = [[_commandBuffer commandQueue] commandBuffer];
        if (next == nil)
            return fail(error, MPSGraphMakeError(@"the command queue gave no command buffer to continue with"));
        submitted = [[(id)_commandBuffer retain] autorelease];
        [submitted commit];
        [(id)_commandBuffer release];
        _commandBuffer = [(id)next retain];
    } else {
        return fail(error, MPSGraphMakeError(@"an operation that needs results on the CPU can only be encoded into an MPSCommandBuffer"));
    }
    [submitted waitUntilCompleted];
    if (submitted.status == MTLCommandBufferStatusError)
        return fail(error, submitted.error ?: MPSGraphMakeError(@"the command buffer failed"));
    return YES;
}

- (void)setRunContext:(id)context
{
    _runContext = context;
}

- (id)runContext
{
    return _runContext;
}

@end

// Compiled pipelines, per device and source text.
static NSMutableDictionary *gPipelines;
static pthread_mutex_t gPipelineLock = PTHREAD_MUTEX_INITIALIZER;

static id<MTLComputePipelineState> pipelineFor(id<MTLDevice> device, NSString *source, const char *function,
                                               NSError **error)
{
    NSValue *deviceKey = [NSValue valueWithPointer:(const void *)device];
    pthread_mutex_lock(&gPipelineLock);
    if (gPipelines == nil)
        gPipelines = [[NSMutableDictionary alloc] init];
    NSMutableDictionary *perDevice = gPipelines[deviceKey];
    if (perDevice == nil) {
        perDevice = [NSMutableDictionary dictionary];
        gPipelines[deviceKey] = perDevice;
        // the cache keeps the device alive along with its pipelines
        [(id)device retain];
    }
    // one source holds several functions, so the function is part of the key
    NSString *key = [NSString stringWithFormat:@"%s:%@", function, source];
    id<MTLComputePipelineState> pipeline = [[perDevice[key] retain] autorelease];
    pthread_mutex_unlock(&gPipelineLock);
    if (pipeline != nil)
        return pipeline;

    NSError *compileError = nil;
    id<MTLLibrary> library = [device newLibraryWithSource:source options:nil error:&compileError];
    if (library == nil) {
        fail(error, MPSGraphMakeError(@"cannot compile kernel %s: %@", function,
                                      compileError.localizedDescription ?: @"unknown error"));
        return nil;
    }
#if __LP64__
    MTLFunctionDescriptor *descriptor = [MTLFunctionDescriptor functionDescriptor];
    descriptor.name = [NSString stringWithUTF8String:function];
    id<MTLFunction> fn = [library newFunctionWithDescriptor:descriptor error:&compileError];
#else
    // 32-bit Metal has no function descriptors
    id<MTLFunction> fn = [library newFunctionWithName:[NSString stringWithUTF8String:function]];
#endif
    [(id)library release];
    if (fn == nil) {
        fail(error, MPSGraphMakeError(@"cannot create kernel function %s: %@", function,
                                      compileError.localizedDescription ?: @"unknown error"));
        return nil;
    }
    pipeline = [device newComputePipelineStateWithFunction:fn error:&compileError];
    [(id)fn release];
    if (pipeline == nil) {
        fail(error, MPSGraphMakeError(@"cannot make a pipeline for kernel %s: %@", function,
                                      compileError.localizedDescription ?: @"unknown error"));
        return nil;
    }
    pthread_mutex_lock(&gPipelineLock);
    if (perDevice[key] == nil)
        perDevice[key] = pipeline;
    pthread_mutex_unlock(&gPipelineLock);
    return [(id)pipeline autorelease];
}

BOOL MPSGraphEncoderDispatch(MPSGraphEncoder *encoder, char *source, const char *function,
                             const MPSGraphBinding *bindings, NSUInteger bindingCount,
                             const void *params, size_t paramsSize, NSUInteger threads, NSError **error)
{
    if (source == NULL)
        return fail(error, MPSGraphMakeError(@"kernel %s is not available for these data types", function));
    NSString *text = [[[NSString alloc] initWithBytesNoCopy:source
                                                     length:strlen(source)
                                                   encoding:NSUTF8StringEncoding
                                               freeWhenDone:YES] autorelease];
    if (threads == 0)
        return YES;
    id<MTLComputePipelineState> pipeline = pipelineFor([encoder device], text, function, error);
    if (pipeline == nil)
        return NO;
    id<MTLComputeCommandEncoder> compute = [encoder computeEncoder];
    if (compute == nil)
        return fail(error, MPSGraphMakeError(@"the command buffer gave no compute encoder"));
    [compute setComputePipelineState:pipeline];
    for (NSUInteger i = 0; i < bindingCount; i++)
        [compute setBuffer:bindings[i].buffer offset:bindings[i].offset atIndex:i];
    if (params != NULL)
        [compute setBytes:params length:paramsSize atIndex:bindingCount];
    NSUInteger width = pipeline.maxTotalThreadsPerThreadgroup;
    if (width == 0 || width > 256)
        width = 256;
    NSUInteger groups = (threads + width - 1) / width;
    [compute dispatchThreadgroups:MTLSizeMake(groups, 1, 1) threadsPerThreadgroup:MTLSizeMake(width, 1, 1)];
    return YES;
}

uint64_t MPSGraphPackedStrides(const MPSGraphTypeInfo *type, int64_t strides[MPSGRAPH_MAX_RANK])
{
    uint64_t count = 1;
    for (int32_t d = type->rank; d > 0; d--) {
        strides[d - 1] = (int64_t)count;
        count *= (uint64_t)type->shape[d - 1];
    }
    return count;
}

BOOL MPSGraphEncodeStridedCopy(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst,
                               const MPSGraphCopyParams *params, NSError **error)
{
    MPSGraphBinding bindings[2] = {
        { src->buffer, src->offset },
        { dst->buffer, dst->offset },
    };
    return MPSGraphEncoderDispatch(encoder, MPSGraphMSLCopy(src->type.dataType, dst->type.dataType), "mpsgraph_copy",
                                   bindings, 2, params, sizeof(*params), params->count, error);
}

BOOL MPSGraphEncodeContiguousCopy(MPSGraphEncoder *encoder, const MPSGraphValue *src, const MPSGraphValue *dst,
                                  NSError **error)
{
    int64_t count = MPSGraphTypeElementCount(&src->type);
    if (count < 0 || count != MPSGraphTypeElementCount(&dst->type))
        return fail(error, MPSGraphMakeError(@"cannot copy between tensors of %lld and %lld elements",
                                             (long long)count, (long long)MPSGraphTypeElementCount(&dst->type)));
    if (count > UINT32_MAX)
        return fail(error, MPSGraphMakeError(@"tensor of %lld elements is too large", (long long)count));
    MPSGraphCopyParams params;
    memset(&params, 0, sizeof(params));
    params.count = (uint32_t)count;
    params.rank = 1;
    params.shape[0] = (uint32_t)count;
    params.srcStride[0] = 1;
    params.dstStride[0] = 1;
    return MPSGraphEncodeStridedCopy(encoder, src, dst, &params, error);
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

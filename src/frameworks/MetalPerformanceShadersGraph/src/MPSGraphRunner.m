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

// Running a graph: the operations the targets need are put in dependency order, each is inferred
// with the shapes it gets and encoded into one Metal command buffer, and the target tensors come
// back as MPSGraphTensorData over shared Metal buffers (valid once the command buffer completes).
// MPSGraph's run/runAsync/encode methods and MPSGraphExecutable's all end up in MPSGraphRunGraph.

#import "MPSGraphKernel.h"
#import "MPSGraphRun.h"
#import <MetalPerformanceShadersGraph/MPSGraphExecutable.h>

#include <stdlib.h>
#include <string.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

static BOOL fail(NSError **error, NSError *value)
{
    if (error != NULL)
        *error = value;
    return NO;
}

static NSValue *keyFor(id object)
{
    return [NSValue valueWithPointer:(const void *)object];
}

// A tensor's value in a run, and whether its buffer belongs to something that outlives the run
// (a constant, a variable or a fed tensor), so that results never hand it out.
typedef struct ValueSlot {
    MPSGraphValue value;
    BOOL persistent;
    BOOL hostReady;
} ValueSlot;

@interface MPSGraphRunContext : NSObject
{
@public
    MPSGraphEncoder *encoder;
    NSDictionary *feeds;
    NSMutableDictionary *slotIndex;
    NSMutableData *slots;
    NSMutableArray *completionWrites;
    // operations already encoded; a region starts with its caller's
    NSMutableSet *done;
    MPSGraphRunContext *parent;
    NSDictionary *callables;
    NSUInteger depth;
}
@end

@implementation MPSGraphRunContext
- (void)dealloc
{
    [encoder release];
    [feeds release];
    [slotIndex release];
    [slots release];
    [completionWrites release];
    [done release];
    [callables release];
    [super dealloc];
}
@end

static ValueSlot *slotAt(MPSGraphRunContext *ctx, NSUInteger index)
{
    return &((ValueSlot *)ctx->slots.mutableBytes)[index];
}

static NSUInteger addSlot(MPSGraphRunContext *ctx, MPSGraphTensor *tensor, const ValueSlot *slot)
{
    NSUInteger index = ctx->slots.length / sizeof(ValueSlot);
    [ctx->slots appendBytes:slot length:sizeof(*slot)];
    ctx->slotIndex[keyFor(tensor)] = @(index);
    return index;
}

static const void *hostDataOf(const ValueSlot *slot)
{
    if (!slot->hostReady || slot->value.buffer == nil)
        return NULL;
    const uint8_t *contents = [slot->value.buffer contents];
    return contents != NULL ? contents + slot->value.offset : NULL;
}

// The slot of a tensor computed earlier in this region or an enclosing one.
static BOOL findSlot(MPSGraphRunContext *ctx, MPSGraphTensor *tensor, ValueSlot *out)
{
    for (MPSGraphRunContext *c = ctx; c != nil; c = c->parent) {
        NSNumber *index = c->slotIndex[keyFor(tensor)];
        if (index != nil) {
            *out = *slotAt(c, index.unsignedIntegerValue);
            return YES;
        }
    }
    return NO;
}

static BOOL isAvailable(MPSGraphRunContext *ctx, MPSGraphTensor *tensor)
{
    ValueSlot slot;
    return ctx->feeds[tensor] != nil || findSlot(ctx, tensor, &slot);
}

// The slot of a tensor: computed earlier in the run, or fed.
static BOOL slotForTensor(MPSGraphRunContext *ctx, MPSGraphTensor *tensor, ValueSlot *out, NSError **error)
{
    if (findSlot(ctx, tensor, out))
        return YES;
    MPSGraphTensorData *data = ctx->feeds[tensor];
    if (data == nil)
        return fail(error, MPSGraphMakeError(@"tensor of operation %@ has no value", tensor.operation.name));
    ValueSlot slot;
    memset(&slot, 0, sizeof(slot));
    if (![data _getValue:&slot.value hostReady:&slot.hostReady encoder:ctx->encoder error:error])
        return NO;
    slot.persistent = YES;
    addSlot(ctx, tensor, &slot);
    *out = slot;
    return YES;
}

// ---- scheduling ----

static void appendOperation(MPSGraphOperation *root, MPSGraphRunContext *ctx, NSMutableSet *done, NSMutableArray *order)
{
    if ([done containsObject:keyFor(root)])
        return;
    // iterative depth-first walk: an operation is appended after everything it depends on
    NSMutableArray<MPSGraphOperation *> *stack = [NSMutableArray arrayWithObject:root];
    NSMutableSet *entered = [NSMutableSet set];
    while (stack.count > 0) {
        MPSGraphOperation *op = stack.lastObject;
        NSValue *key = keyFor(op);
        if ([done containsObject:key]) {
            [stack removeLastObject];
            continue;
        }
        if (![entered containsObject:key]) {
            [entered addObject:key];
            NSMutableArray<MPSGraphOperation *> *dependencies = [NSMutableArray array];
            for (MPSGraphTensor *input in op.inputTensors) {
                if (input.operation != nil && !isAvailable(ctx, input))
                    [dependencies addObject:input.operation];
            }
            [dependencies addObjectsFromArray:op.controlDependencies];
            for (MPSGraphOperation *dependency in dependencies.reverseObjectEnumerator) {
                // an operation entered but not done is on the stack: a cycle, which a graph built
                // through the API cannot have; skip it rather than loop
                if (![done containsObject:keyFor(dependency)] && ![entered containsObject:keyFor(dependency)])
                    [stack addObject:dependency];
            }
            continue;
        }
        [stack removeLastObject];
        [done addObject:key];
        [order addObject:op];
    }
}

static NSArray<MPSGraphOperation *> *schedule(MPSGraphRunContext *ctx, NSArray<MPSGraphTensor *> *targetTensors,
                                              NSArray<MPSGraphOperation *> *targetOperations)
{
    NSMutableSet *done = [NSMutableSet setWithSet:ctx->done];
    NSMutableArray<MPSGraphOperation *> *order = [NSMutableArray array];
    for (MPSGraphTensor *tensor in targetTensors) {
        if (tensor.operation != nil && !isAvailable(ctx, tensor))
            appendOperation(tensor.operation, ctx, done, order);
    }
    // operations with side effects (assignments) after everything else that does not need them
    for (int pass = 0; pass < 2; pass++) {
        for (MPSGraphOperation *op in targetOperations) {
            const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
            BOOL sideEffect = kernel != NULL && (kernel->flags & MPSGraphKernelSideEffect);
            if (sideEffect == (pass == 1))
                appendOperation(op, ctx, done, order);
        }
    }
    return order;
}

// ---- encoding ----

static BOOL encodeOperation(MPSGraphRunContext *ctx, MPSGraphOperation *op, NSError **error)
{
    const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
    if (kernel == NULL)
        return fail(error, MPSGraphMakeError(@"operation %@ has no implementation", op.name));
    if (kernel->flags & MPSGraphKernelMustBeFed)
        return fail(error, MPSGraphMakeError(@"%s %@ was not fed", kernel->name, op.name));

    NSArray<MPSGraphTensor *> *inputTensors = op.inputTensors;
    NSUInteger inputCount = inputTensors.count;
    ValueSlot *inputSlots = calloc(inputCount ? inputCount : 1, sizeof(ValueSlot));
    MPSGraphTypeInfo *inputTypes = calloc(inputCount ? inputCount : 1, sizeof(MPSGraphTypeInfo));
    MPSGraphValue *inputValues = calloc(inputCount ? inputCount : 1, sizeof(MPSGraphValue));
    BOOL ok = YES;
    for (NSUInteger i = 0; ok && i < inputCount; i++)
        ok = slotForTensor(ctx, inputTensors[i], &inputSlots[i], error);
    for (NSUInteger i = 0; ok && i < inputCount; i++) {
        const ValueSlot *slot = &inputSlots[i];
        inputValues[i] = slot->value;
        inputTypes[i] = slot->value.type;
        inputTypes[i].hostData = hostDataOf(slot);
        inputValues[i].type.hostData = inputTypes[i].hostData;
    }

    NSMutableData *outputTypes = [NSMutableData data];
    if (ok)
        ok = MPSGraphInferOperation(op, inputTypes, inputCount, outputTypes, error);
    NSArray<MPSGraphTensor *> *outputTensors = op.outputTensors;
    NSUInteger outputCount = outputTypes.length / sizeof(MPSGraphTypeInfo);
    if (ok && outputCount != outputTensors.count)
        ok = fail(error, MPSGraphMakeError(@"%s %@ gives %lu outputs where the graph has %lu", kernel->name, op.name,
                                           (unsigned long)outputCount, (unsigned long)outputTensors.count));
    const MPSGraphTypeInfo *types = outputTypes.bytes;
    BOOL dynamic = (kernel->flags & MPSGraphKernelDynamicOutputs) != 0;
    for (NSUInteger i = 0; ok && !dynamic && i < outputCount; i++) {
        if (MPSGraphTypeElementCount(&types[i]) < 0 || MPSGraphElementSize(types[i].dataType) == 0)
            ok = fail(error, MPSGraphMakeError(@"%s %@: output %lu has no known shape or a data type kernels cannot store",
                                               kernel->name, op.name, (unsigned long)i));
    }

    MPSGraphValue *outputValues = calloc(outputCount ? outputCount : 1, sizeof(MPSGraphValue));
    ValueSlot *outputSlots = calloc(outputCount ? outputCount : 1, sizeof(ValueSlot));
    if (ok && kernel->provide != NULL) {
        outputSlots[0].value.type = types[0];
        ok = kernel->provide(ctx->encoder, op, &outputSlots[0].value, &outputSlots[0].hostReady, error);
        outputSlots[0].persistent = YES;
        outputSlots[0].value.type.hostData = NULL;
    } else if (ok && (kernel->flags & MPSGraphKernelAliasesInput)) {
        if (inputCount == 0) {
            ok = fail(error, MPSGraphMakeError(@"%s has no operand to share storage with", kernel->name));
        } else {
            outputSlots[0] = inputSlots[0];
            outputSlots[0].value.type = types[0];
            outputSlots[0].value.type.hostData = NULL;
        }
    } else if (ok) {
        for (NSUInteger i = 0; ok && i < outputCount; i++) {
            outputValues[i].type = types[i];
            outputValues[i].type.hostData = NULL;
            if (dynamic)
                continue;
            NSUInteger length = (NSUInteger)MPSGraphTypeElementCount(&types[i]) * MPSGraphElementSize(types[i].dataType);
            outputValues[i].buffer = [ctx->encoder bufferWithLength:length];
            outputValues[i].offset = 0;
            if (outputValues[i].buffer == nil)
                ok = fail(error, MPSGraphMakeError(@"cannot allocate %lu bytes", (unsigned long)length));
        }
        if (ok && kernel->encode != NULL)
            ok = kernel->encode(ctx->encoder, op, inputValues, inputCount, outputValues, outputCount, error);
        for (NSUInteger i = 0; ok && dynamic && i < outputCount; i++) {
            if (outputValues[i].buffer == nil)
                ok = fail(error, MPSGraphMakeError(@"%s %@ gave no value for output %lu", kernel->name, op.name,
                                                   (unsigned long)i));
            outputValues[i].type.hostData = NULL;
        }
        for (NSUInteger i = 0; i < outputCount; i++) {
            outputSlots[i].value = outputValues[i];
            outputSlots[i].hostReady = (kernel->flags & MPSGraphKernelHostOutputs) != 0;
        }
    }
    for (NSUInteger i = 0; ok && i < outputCount; i++)
        addSlot(ctx, outputTensors[i], &outputSlots[i]);
    if (ok)
        [ctx->done addObject:keyFor(op)];

    free(inputSlots);
    free(inputTypes);
    free(inputValues);
    free(outputValues);
    free(outputSlots);
    return ok;
}

// Writes a result into the tensor data the caller supplied for it.
static BOOL writeResult(MPSGraphRunContext *ctx, const ValueSlot *slot, MPSGraphTensorData *destination, NSError **error)
{
    MPSGraphValue dst;
    if ([destination _getWritableValue:&dst]) {
        if (MPSGraphTypeElementCount(&dst.type) != MPSGraphTypeElementCount(&slot->value.type))
            return fail(error, MPSGraphMakeError(@"result tensor data of shape %@ does not fit a result of shape %@",
                                                 destination.shape, MPSGraphShapeFromType(&slot->value.type)));
        return MPSGraphEncodeContiguousCopy(ctx->encoder, &slot->value, &dst, error);
    }
    // no buffer to write to: convert into a staging buffer and hand it over once the run is done
    MPSGraphValue staging;
    staging.type = MPSGraphTypeFromShape(destination.dataType, destination.shape);
    if (MPSGraphTypeElementCount(&staging.type) != MPSGraphTypeElementCount(&slot->value.type))
        return fail(error, MPSGraphMakeError(@"result tensor data of shape %@ does not fit a result of shape %@",
                                             destination.shape, MPSGraphShapeFromType(&slot->value.type)));
    NSUInteger length = (NSUInteger)MPSGraphTypeElementCount(&staging.type) * MPSGraphElementSize(staging.type.dataType);
    staging.buffer = [ctx->encoder bufferWithLength:length];
    staging.offset = 0;
    if (staging.buffer == nil || ![destination _canWriteBytesLater])
        return fail(error, MPSGraphMakeError(@"result tensor data cannot be written to"));
    if (!MPSGraphEncodeContiguousCopy(ctx->encoder, &slot->value, &staging, error))
        return NO;
    [ctx->completionWrites addObject:@[ destination, staging.buffer, @(length) ]];
    return YES;
}

// The slot's value in a buffer of its own, for results that must not change under their reader.
static BOOL ownValue(MPSGraphRunContext *ctx, const ValueSlot *slot, MPSGraphValue *out, NSError **error)
{
    MPSGraphValue value = slot->value;
    if (slot->persistent || value.offset != 0) {
        NSUInteger length = (NSUInteger)MPSGraphTypeElementCount(&value.type) * MPSGraphElementSize(value.type.dataType);
        MPSGraphValue copy = value;
        copy.buffer = [ctx->encoder bufferWithLength:length];
        copy.offset = 0;
        if (copy.buffer == nil || !MPSGraphEncodeContiguousCopy(ctx->encoder, &value, &copy, error))
            return NO;
        value = copy;
    }
    value.type.hostData = NULL;
    *out = value;
    return YES;
}

// ---- regions ----

#define MPSGRAPH_MAX_REGION_DEPTH 64

BOOL MPSGraphEncodeRegion(MPSGraphEncoder *encoder,
                          NSArray<MPSGraphTensor *> *arguments, const MPSGraphValue *argumentValues,
                          NSArray<MPSGraphTensor *> *results, NSArray<MPSGraphOperation *> *targetOperations,
                          MPSGraphValue *resultValues, BOOL isolated, NSDictionary *callables, NSError **error)
{
    MPSGraphRunContext *caller = [encoder runContext];
    if (caller->depth >= MPSGRAPH_MAX_REGION_DEPTH)
        return fail(error, MPSGraphMakeError(@"control flow and calls are nested too deeply (recursive call?)"));
    NSError *regionError = nil;
    BOOL ok = YES;
    // a loop may encode many regions: do not let their temporary objects pile up until the run ends
    @autoreleasepool {
        MPSGraphRunContext *ctx = [[[MPSGraphRunContext alloc] init] autorelease];
        ctx->encoder = [encoder retain];
        ctx->feeds = [(isolated ? @{} : caller->feeds) copy];
        ctx->slotIndex = [[NSMutableDictionary alloc] init];
        ctx->slots = [[NSMutableData alloc] init];
        ctx->done = isolated ? [[NSMutableSet alloc] init] : [caller->done mutableCopy];
        ctx->parent = isolated ? nil : caller;
        ctx->callables = [(callables ?: caller->callables) retain];
        ctx->depth = caller->depth + 1;
        for (NSUInteger i = 0; i < arguments.count; i++) {
            ValueSlot slot;
            memset(&slot, 0, sizeof(slot));
            slot.value = argumentValues[i];
            slot.persistent = YES;
            slot.hostReady = slot.value.type.hostData != NULL;
            slot.value.type.hostData = NULL;
            addSlot(ctx, arguments[i], &slot);
        }

        [encoder setRunContext:ctx];
        for (MPSGraphOperation *op in schedule(ctx, results, targetOperations)) {
            ok = encodeOperation(ctx, op, &regionError);
            if (!ok)
                break;
        }
        for (NSUInteger i = 0; ok && i < results.count; i++) {
            ValueSlot slot;
            ok = slotForTensor(ctx, results[i], &slot, &regionError) &&
                 ownValue(ctx, &slot, &resultValues[i], &regionError);
        }
        [encoder setRunContext:caller];
        [regionError retain];
    }
    [regionError autorelease];
    if (!ok && error != NULL)
        *error = regionError;
    return ok;
}

NSDictionary *MPSGraphEncoderCallables(MPSGraphEncoder *encoder)
{
    return ((MPSGraphRunContext *)[encoder runContext])->callables;
}

static MPSGraphTensorDataDictionary *encodeRun(MPSGraphRunContext *ctx, NSArray<MPSGraphTensor *> *targetTensors,
                                               NSArray<MPSGraphOperation *> *targetOperations,
                                               MPSGraphTensorDataDictionary *resultsDictionary, NSError **error)
{
    NSMutableArray<MPSGraphTensor *> *targets = [NSMutableArray arrayWithArray:targetTensors ?: @[]];
    if (resultsDictionary != nil)
        [targets addObjectsFromArray:resultsDictionary.allKeys];
    for (MPSGraphOperation *op in schedule(ctx, targets, targetOperations)) {
        if (!encodeOperation(ctx, op, error))
            return nil;
    }

    if (resultsDictionary != nil) {
        for (MPSGraphTensor *tensor in resultsDictionary) {
            ValueSlot slot;
            if (!slotForTensor(ctx, tensor, &slot, error) ||
                !writeResult(ctx, &slot, resultsDictionary[tensor], error))
                return nil;
        }
        return resultsDictionary;
    }

    NSMutableDictionary *results = [NSMutableDictionary dictionaryWithCapacity:targets.count];
    for (MPSGraphTensor *tensor in targets) {
        if (results[tensor] != nil)
            continue;
        ValueSlot slot;
        MPSGraphValue value;
        if (!slotForTensor(ctx, tensor, &slot, error) || !ownValue(ctx, &slot, &value, error))
            return nil;
        MPSGraphTensorData *data = [[MPSGraphTensorData alloc] initWithMTLBuffer:value.buffer
                                                                           shape:MPSGraphShapeFromType(&value.type)
                                                                        dataType:value.type.dataType];
        if (data == nil)
            return fail(error, MPSGraphMakeError(@"cannot wrap the result in tensor data")), nil;
        results[tensor] = data;
        [data release];
    }
    return results;
}

// ---- running ----

static id<MTLDevice> deviceForFeeds(MPSGraphTensorDataDictionary *feeds)
{
    for (MPSGraphTensor *tensor in feeds) {
        id<MTLDevice> device = feeds[tensor].device.metalDevice;
        if (device != nil)
            return device;
    }
    return [(id)MTLCreateSystemDefaultDevice() autorelease];
}

MPSGraphTensorDataDictionary *MPSGraphRunGraph(MPSGraph *graph, MPSGraphRunRequest *request, NSError **error)
{
    id<MTLCommandBuffer> commandBuffer = request->commandBuffer;
    id<MTLCommandQueue> queue = request->commandQueue;
    id<MTLDevice> device = commandBuffer != nil ? commandBuffer.device
                         : (queue != nil ? queue.device : deviceForFeeds(request->feeds));
    if (device == nil)
        return fail(error, MPSGraphMakeError(@"there is no Metal device to run the graph on")), nil;
    if (commandBuffer == nil) {
        if (queue == nil)
            queue = [graph _commandQueueForDevice:device];
        commandBuffer = [queue commandBuffer];
        if (commandBuffer == nil)
            return fail(error, MPSGraphMakeError(@"the command queue gave no command buffer")), nil;
    }

    MPSGraphRunContext *ctx = [[[MPSGraphRunContext alloc] init] autorelease];
    ctx->encoder = [[MPSGraphEncoder alloc] initWithDevice:device commandBuffer:commandBuffer];
    ctx->feeds = [request->feeds ?: @{} copy];
    ctx->slotIndex = [[NSMutableDictionary alloc] init];
    ctx->slots = [[NSMutableData alloc] init];
    ctx->completionWrites = [[NSMutableArray alloc] init];
    ctx->done = [[NSMutableSet alloc] init];
    ctx->callables = [request->callables retain];
    [ctx->encoder setRunContext:ctx];
    [ctx->encoder setOwnsCommandBuffer:request->commandBuffer == nil];

    for (NSArray *wait in request->waitEvents)
        [commandBuffer encodeWaitForEvent:wait[0] value:[wait[1] unsignedLongLongValue]];
    MPSGraphTensorDataDictionary *results = encodeRun(ctx, request->targetTensors, request->targetOperations,
                                                      request->resultsDictionary, error);
    [ctx->encoder endEncoding];
    [ctx->encoder setRunContext:nil];
    if (results == nil)
        return nil;
    // operations that wait for results on the CPU go on in a new command buffer
    if (request->commandBuffer == nil)
        commandBuffer = [ctx->encoder currentCommandBuffer];
    for (NSArray *signal in request->signalEvents)
        [commandBuffer encodeSignalEvent:signal[0] value:[signal[1] unsignedLongLongValue]];

    // keep the run's buffers until the GPU is done with them, then finish the late writes
    NSArray *retained = [[ctx->encoder retainedObjects] copy];
    NSArray *writes = [ctx->completionWrites copy];
    MPSGraphRunHandler scheduled = request->scheduledHandler;
    MPSGraphRunHandler completed = request->completionHandler;
    [results retain];
    if (scheduled != nil) {
        [commandBuffer addScheduledHandler:^(id<MTLCommandBuffer> buffer) {
            scheduled(results, buffer.error);
        }];
    }
    [commandBuffer addCompletedHandler:^(id<MTLCommandBuffer> buffer) {
        for (NSArray *write in writes) {
            MPSGraphTensorData *destination = write[0];
            id<MTLBuffer> staging = write[1];
            [destination _writeBytesLater:[staging contents] length:[write[2] unsignedIntegerValue]];
        }
        if (completed != nil)
            completed(results, buffer.error);
        [results release];
        [retained release];
        [writes release];
    }];

    if (request->commandBuffer == nil) {
        [commandBuffer commit];
        if (request->waitUntilCompleted)
            [commandBuffer waitUntilCompleted];
    }
    return results;
}

@implementation MPSGraph (MPSGraphRun)

- (id<MTLCommandQueue>)_commandQueueForDevice:(id<MTLDevice>)device
{
    @synchronized(self) {
        if (_commandQueues == nil)
            _commandQueues = [[NSMutableDictionary alloc] init];
        NSValue *key = keyFor(device);
        id<MTLCommandQueue> queue = _commandQueues[key];
        if (queue == nil) {
            queue = [device newCommandQueue];
            if (queue == nil)
                return nil;
            _commandQueues[key] = queue;
            [(id)queue release];
        }
        return [[(id)queue retain] autorelease];
    }
}

@end

@implementation MPSGraphExecutionDescriptor (MPSGraphRun)

- (NSArray *)_waitEvents
{
    @synchronized(self) {
        return [[_waitEvents copy] autorelease];
    }
}

- (NSArray *)_signalEvents
{
    @synchronized(self) {
        return [[_signalEvents copy] autorelease];
    }
}

@end

@implementation MPSGraphExecutableExecutionDescriptor (MPSGraphRun)

- (NSArray *)_waitEvents
{
    @synchronized(self) {
        return [[_waitEvents copy] autorelease];
    }
}

- (NSArray *)_signalEvents
{
    @synchronized(self) {
        return [[_signalEvents copy] autorelease];
    }
}

@end

// Events as [event, value] pairs, from the descriptor's records.
NSArray *MPSGraphEventPairs(NSArray *records)
{
    NSMutableArray *pairs = [NSMutableArray arrayWithCapacity:records.count];
    for (NSDictionary *record in records) {
        if (record[@"event"] != nil && record[@"value"] != nil)
            [pairs addObject:@[ record[@"event"], record[@"value"] ]];
    }
    return pairs;
}

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

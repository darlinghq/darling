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

// MPSGraphControlFlowOps: if/then/else, while and for loops and control dependencies.
//
// The blocks run when the graph is built: the operations they add are the region of the control
// flow operation. A region's arguments (loop index and iteration values) are placeholder-like
// operations that the control flow operation binds each time it encodes the region. Values the
// region reads from outside are made operands of the control flow operation, so they are ready
// before it runs. While it runs, the CPU waits for the GPU to get predicates and loop bounds, and
// encodes the chosen branch, or one copy of the body per iteration, into the next command buffer.
// Every value of a finished region is copied out, so that loop-carried values keep what they were.

#import "MPSGraphKernel.h"
#import "MPSGraphRun.h"
#import <MetalPerformanceShadersGraph/MPSGraphControlFlowOps.h>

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

// ---- types recorded in attributes ----

static NSDictionary *typeRecord(MPSGraphTensor *tensor)
{
    NSMutableDictionary *record = [NSMutableDictionary dictionaryWithObject:@(tensor.dataType) forKey:@"dataType"];
    if (tensor.shape != nil)
        record[@"shape"] = tensor.shape;
    return record;
}

static MPSGraphTypeInfo typeFromRecord(NSDictionary *record)
{
    return MPSGraphTypeFromShape((MPSDataType)[record[@"dataType"] unsignedIntValue], record[@"shape"]);
}

// The type both branches can produce: dimensions they disagree on are unknown.
static NSDictionary *mergeRecords(MPSGraphTensor *a, MPSGraphTensor *b)
{
    NSDictionary *record = typeRecord(a);
    if (b == nil || [record[@"shape"] isEqual:b.shape])
        return record;
    NSMutableDictionary *merged = [[record mutableCopy] autorelease];
    MPSShape *x = a.shape, *y = b.shape;
    if (x == nil || y == nil || x.count != y.count) {
        [merged removeObjectForKey:@"shape"];
        return merged;
    }
    NSMutableArray *shape = [NSMutableArray array];
    for (NSUInteger i = 0; i < x.count; i++)
        [shape addObject:[x[i] isEqual:y[i]] ? x[i] : @(-1)];
    merged[@"shape"] = shape;
    return merged;
}

// ---- kernels ----

static BOOL inferArgument(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo type = typeFromRecord(MPSGraphOperationAttributes(op)[@"type"]);
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static BOOL inferControl(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                         MPSGraphTypeList *outputs, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    if (attributes[@"error"] != nil)
        return fail(error, MPSGraphMakeError(@"%@", attributes[@"error"]));
    for (NSDictionary *record in attributes[@"resultTypes"]) {
        MPSGraphTypeInfo type = typeFromRecord(record);
        MPSGraphTypeListAppend(outputs, &type);
    }
    return YES;
}

// The first element of a scalar operand once it is on the CPU, waiting for the GPU if need be.
static BOOL readScalar(MPSGraphEncoder *encoder, const MPSGraphValue *value, int64_t *integer, double *number,
                       NSError **error)
{
    if (MPSGraphTypeElementCount(&value->type) != 1)
        return fail(error, MPSGraphMakeError(@"expected a scalar, got %lld elements",
                                             (long long)MPSGraphTypeElementCount(&value->type)));
    const uint8_t *data = value->type.hostData;
    if (data == NULL) {
        if (![encoder commitAndWait:error])
            return NO;
        data = (const uint8_t *)[value->buffer contents];
        if (data == NULL)
            return fail(error, MPSGraphMakeError(@"cannot read a scalar back from the GPU"));
        data += value->offset;
    }
    int64_t i = 0;
    double d = 0;
    switch (value->type.dataType) {
        case MPSDataTypeFloat32: { float v; memcpy(&v, data, 4); d = v; i = (int64_t)v; break; }
        case MPSDataTypeFloat16: { _Float16 v; memcpy(&v, data, 2); d = (double)v; i = (int64_t)(double)v; break; }
        case MPSDataTypeBool:
        case MPSDataTypeUInt8: i = data[0]; d = (double)i; break;
        case MPSDataTypeInt8: i = (int8_t)data[0]; d = (double)i; break;
        case MPSDataTypeInt16: { int16_t v; memcpy(&v, data, 2); i = v; d = (double)i; break; }
        case MPSDataTypeUInt16: { uint16_t v; memcpy(&v, data, 2); i = v; d = (double)i; break; }
        case MPSDataTypeInt32: { int32_t v; memcpy(&v, data, 4); i = v; d = (double)i; break; }
        case MPSDataTypeUInt32: { uint32_t v; memcpy(&v, data, 4); i = v; d = (double)i; break; }
        case MPSDataTypeInt64:
        case MPSDataTypeUInt64: { memcpy(&i, data, 8); d = (double)i; break; }
        default:
            return fail(error, MPSGraphMakeError(@"unsupported scalar data type 0x%x", (unsigned)value->type.dataType));
    }
    if (integer != NULL)
        *integer = i;
    if (number != NULL)
        *number = d;
    return YES;
}

// Encodes a region recorded as { args, results, targets } with the given argument values.
static BOOL runRegion(MPSGraphEncoder *encoder, NSDictionary *region, const MPSGraphValue *arguments,
                      MPSGraphValue *results, NSError **error)
{
    return MPSGraphEncodeRegion(encoder, region[@"args"], arguments, region[@"results"], region[@"targets"],
                                results, NO, nil, error);
}

// Checks that what a region returned has the data types of the operation's results.
static BOOL storeResults(MPSGraphOperation *op, const MPSGraphValue *values, NSUInteger count,
                         const MPSGraphValue *outputs, NSError **error)
{
    for (NSUInteger i = 0; i < count; i++) {
        if (values[i].type.dataType != outputs[i].type.dataType)
            return fail(error, MPSGraphMakeError(@"%@: result %lu has data type 0x%x, expected 0x%x", op.name,
                                                 (unsigned long)i, (unsigned)values[i].type.dataType,
                                                 (unsigned)outputs[i].type.dataType));
        ((MPSGraphValue *)outputs)[i] = values[i];
    }
    return YES;
}

static BOOL encodeIf(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                     NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    double predicate;
    if (!readScalar(encoder, &inputs[0], NULL, &predicate, error))
        return NO;
    NSDictionary *region = MPSGraphOperationAttributes(op)[predicate != 0 ? @"then" : @"else"];
    if (region == nil)
        return YES;
    MPSGraphValue *results = calloc(outputCount ? outputCount : 1, sizeof(MPSGraphValue));
    BOOL ok = runRegion(encoder, region, NULL, results, error) &&
              storeResults(op, results, outputCount, outputs, error);
    free(results);
    return ok;
}

static BOOL encodeWhile(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                        NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    NSDictionary *before = attributes[@"before"], *after = attributes[@"after"];
    NSUInteger initial = [attributes[@"initial"] unsignedIntegerValue];
    NSUInteger forwarded = outputCount;
    MPSGraphValue *current = calloc(initial + 1, sizeof(MPSGraphValue));
    MPSGraphValue *condition = calloc(forwarded + 1, sizeof(MPSGraphValue));
    memcpy(current, inputs, initial * sizeof(MPSGraphValue));
    BOOL ok = YES;
    while (ok) {
        double predicate = 0;
        ok = runRegion(encoder, before, current, condition, error) &&
             readScalar(encoder, &condition[0], NULL, &predicate, error);
        if (!ok || predicate == 0)
            break;
        ok = runRegion(encoder, after, condition + 1, current, error);
    }
    if (ok)
        ok = storeResults(op, condition + 1, forwarded, outputs, error);
    free(current);
    free(condition);
    return ok;
}

static BOOL encodeFor(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                      NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSDictionary *attributes = MPSGraphOperationAttributes(op);
    NSDictionary *body = attributes[@"body"];
    NSUInteger bounds = [attributes[@"bounds"] unsignedIntegerValue];
    int64_t lower = 0, upper = 0, step = 1;
    if (bounds == 1) {
        if (!readScalar(encoder, &inputs[0], &upper, NULL, error))
            return NO;
    } else if (!readScalar(encoder, &inputs[0], &lower, NULL, error) ||
               !readScalar(encoder, &inputs[1], &upper, NULL, error) ||
               !readScalar(encoder, &inputs[2], &step, NULL, error)) {
        return NO;
    }
    if (step <= 0)
        return fail(error, MPSGraphMakeError(@"%@: the step of a for loop must be positive", op.name));

    NSUInteger count = outputCount;
    MPSGraphValue *arguments = calloc(count + 1, sizeof(MPSGraphValue));
    MPSGraphValue *results = calloc(count + 1, sizeof(MPSGraphValue));
    memcpy(arguments + 1, inputs + bounds, count * sizeof(MPSGraphValue));
    BOOL ok = YES;
    for (int64_t i = lower; ok && i < upper; i += step) {
        // the index has the type and shape of the lower bound (or of the iteration count)
        MPSGraphValue index;
        index.type = inputs[0].type;
        index.offset = 0;
        NSUInteger size = MPSGraphElementSize(index.type.dataType);
        index.buffer = [encoder bufferWithLength:size];
        uint8_t *contents = [index.buffer contents];
        if (contents == NULL) {
            ok = fail(error, MPSGraphMakeError(@"cannot allocate the loop index"));
            break;
        }
        switch (index.type.dataType) {
            case MPSDataTypeFloat32: { float v = (float)i; memcpy(contents, &v, 4); break; }
            case MPSDataTypeFloat16: { _Float16 v = (_Float16)i; memcpy(contents, &v, 2); break; }
            default: memcpy(contents, &i, size); break; // little-endian integers
        }
        index.type.hostData = contents;
        arguments[0] = index;
        ok = runRegion(encoder, body, arguments, results, error);
        if (ok)
            memcpy(arguments + 1, results, count * sizeof(MPSGraphValue));
    }
    if (ok)
        ok = storeResults(op, arguments + 1, count, outputs, error);
    free(arguments);
    free(results);
    return ok;
}

static BOOL inferIdentity(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                          MPSGraphTypeList *outputs, NSError **error)
{
    MPSGraphTypeInfo type = inputs[0];
    MPSGraphTypeListAppend(outputs, &type);
    return YES;
}

static const MPSGraphKernel kControlFlowKernels[] = {
    { "controlArgument", MPSGraphKernelMustBeFed, inferArgument, NULL, NULL, NULL },
    { "controlIdentity", MPSGraphKernelAliasesInput, inferIdentity, NULL, NULL, NULL },
    { "if", MPSGraphKernelDynamicOutputs, inferControl, encodeIf, NULL, NULL },
    { "while", MPSGraphKernelDynamicOutputs, inferControl, encodeWhile, NULL, NULL },
    { "for", MPSGraphKernelDynamicOutputs, inferControl, encodeFor, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kControlFlowKernels)

// ---- building ----

@implementation MPSGraphOperation (MPSGraphControlFlowOps)

- (void)_addControlDependencies:(NSArray<MPSGraphOperation *> *)operations
{
    NSMutableArray *all = [NSMutableArray arrayWithArray:_controlDependencies ?: @[]];
    for (MPSGraphOperation *op in operations) {
        if (op != self && [all indexOfObjectIdenticalTo:op] == NSNotFound)
            [all addObject:op];
    }
    [_controlDependencies release];
    _controlDependencies = [all copy];
}

@end

@interface MPSGraph (MPSGraphControlFlowInternal)
- (NSUInteger)_operationCount;
- (NSArray<MPSGraphOperation *> *)_operationsFrom:(NSUInteger)index;
@end

@implementation MPSGraph (MPSGraphControlFlowInternal)

- (NSUInteger)_operationCount
{
    @synchronized(self) {
        return _operations.count;
    }
}

- (NSArray<MPSGraphOperation *> *)_operationsFrom:(NSUInteger)index
{
    @synchronized(self) {
        return [_operations subarrayWithRange:NSMakeRange(index, _operations.count - index)];
    }
}

@end

// What a block added to the graph: its operations, the values from outside it reads, the control
// dependencies it has on outside operations, and the operations that must run for their effects.
@interface MPSGraphRegionBuilder : NSObject
{
@public
    NSArray<MPSGraphOperation *> *operations;
    NSMutableArray<MPSGraphTensor *> *captures;
    NSMutableArray<MPSGraphOperation *> *dependencies;
    NSMutableArray<MPSGraphOperation *> *targets;
}
@end

@implementation MPSGraphRegionBuilder

- (instancetype)initWithOperations:(NSArray<MPSGraphOperation *> *)ops results:(NSArray<MPSGraphTensor *> *)results
{
    self = [super init];
    if (self == nil)
        return nil;
    operations = [ops copy];
    captures = [[NSMutableArray alloc] init];
    dependencies = [[NSMutableArray alloc] init];
    targets = [[NSMutableArray alloc] init];
    NSMutableSet *own = [NSMutableSet set];
    NSMutableSet *nested = [NSMutableSet set];
    for (MPSGraphOperation *op in ops) {
        [own addObject:[NSValue valueWithNonretainedObject:op]];
        for (MPSGraphOperation *inner in MPSGraphOperationAttributes(op)[@"regionOperations"])
            [nested addObject:[NSValue valueWithNonretainedObject:inner]];
    }
    void (^use)(MPSGraphTensor *) = ^(MPSGraphTensor *tensor) {
        if (tensor.operation != nil && ![own containsObject:[NSValue valueWithNonretainedObject:tensor.operation]] &&
            [captures indexOfObjectIdenticalTo:tensor] == NSNotFound)
            [captures addObject:tensor];
    };
    for (MPSGraphOperation *op in ops) {
        for (MPSGraphTensor *input in op.inputTensors)
            use(input);
        for (MPSGraphOperation *dependency in op.controlDependencies) {
            if (![own containsObject:[NSValue valueWithNonretainedObject:dependency]] &&
                [dependencies indexOfObjectIdenticalTo:dependency] == NSNotFound)
                [dependencies addObject:dependency];
        }
        // operations of an inner region are run by their own control flow operation
        if ([nested containsObject:[NSValue valueWithNonretainedObject:op]])
            continue;
        const MPSGraphKernel *kernel = MPSGraphOperationKernel(op);
        if ((kernel != NULL && (kernel->flags & MPSGraphKernelSideEffect)) ||
            [MPSGraphOperationAttributes(op)[@"sideEffects"] boolValue])
            [targets addObject:op];
    }
    for (MPSGraphTensor *result in results)
        use(result);
    return self;
}

- (void)dealloc
{
    [operations release];
    [captures release];
    [dependencies release];
    [targets release];
    [super dealloc];
}

@end

// QUIRK: an assignment made inside a block of an if operation runs only when a value the block
// returns depends on it through a control dependency (or when the run names it as a target
// operation); otherwise the variable keeps its value. Evidence: black-box observation on macOS 27.3
// arm64 (tier 2). macOS also drops it when the dependent value is a constant, and treats loop
// bodies differently again; neither is replicated. Test: test_quirk_if_block_drops_assignments.
static void dropBranchAssignments(MPSGraphRegionBuilder *region)
{
    for (NSUInteger i = region->targets.count; i > 0; i--) {
        const MPSGraphKernel *kernel = MPSGraphOperationKernel(region->targets[i - 1]);
        if (kernel != NULL && (kernel->flags & MPSGraphKernelSideEffect))
            [region->targets removeObjectAtIndex:i - 1];
    }
}

static MPSGraphTensor *argumentLike(MPSGraph *graph, MPSGraphTensor *tensor)
{
    return [graph _tensorWithKernel:"controlArgument" inputs:@[] attributes:@{ @"type": typeRecord(tensor) } name:nil];
}

static NSArray<MPSGraphTensor *> *argumentsLike(MPSGraph *graph, NSArray<MPSGraphTensor *> *tensors)
{
    NSMutableArray *arguments = [NSMutableArray arrayWithCapacity:tensors.count];
    for (MPSGraphTensor *tensor in tensors)
        [arguments addObject:argumentLike(graph, tensor)];
    return arguments;
}

static NSDictionary *regionRecord(NSArray *arguments, NSArray *results, MPSGraphRegionBuilder *region)
{
    return @{ @"args": arguments, @"results": results, @"targets": region->targets };
}

// Adds the control flow operation: its explicit operands followed by the values its regions read.
// Returns resultCount tensors even when building failed, so that the caller can go on.
static NSArray<MPSGraphTensor *> *addControl(MPSGraph *graph, const char *kernel, NSArray<MPSGraphTensor *> *operands,
                                             NSArray<MPSGraphRegionBuilder *> *regions, NSDictionary *attributes,
                                             NSString *name)
{
    NSMutableArray *inputs = [NSMutableArray arrayWithArray:operands];
    NSMutableArray *operations = [NSMutableArray array];
    NSMutableArray *dependencies = [NSMutableArray array];
    BOOL sideEffects = NO;
    for (MPSGraphRegionBuilder *region in regions) {
        for (MPSGraphTensor *capture in region->captures) {
            if ([inputs indexOfObjectIdenticalTo:capture] == NSNotFound)
                [inputs addObject:capture];
        }
        [operations addObjectsFromArray:region->operations];
        [dependencies addObjectsFromArray:region->dependencies];
        sideEffects = sideEffects || region->targets.count > 0;
    }
    NSMutableDictionary *all = [NSMutableDictionary dictionaryWithDictionary:attributes];
    all[@"regionOperations"] = operations;
    all[@"sideEffects"] = @(sideEffects);
    MPSGraphOperation *op = [graph _addOperationWithKernel:kernel inputs:inputs attributes:all name:name];
    [op _addControlDependencies:dependencies];
    NSUInteger count = [all[@"resultTypes"] count];
    if (op.outputTensors.count != count) {
        NSMutableArray *invalid = [NSMutableArray array];
        for (NSUInteger i = 0; i < count; i++) {
            MPSGraphTensor *tensor = [[MPSGraphTensor alloc] _initWithShape:nil dataType:MPSDataTypeInvalid operation:op];
            [invalid addObject:tensor];
            [tensor release];
        }
        [op _setOutputTensors:invalid];
    }
    return op.outputTensors;
}

@implementation MPSGraph (MPSGraphControlFlowOps)

- (NSArray<MPSGraphTensor *> *)controlDependencyWithOperations:(NSArray<MPSGraphOperation *> *)operations
                                                dependentBlock:(MPSGraphControlFlowDependencyBlock)dependentBlock
                                                          name:(NSString *)name
{
    NSUInteger start = [self _operationCount];
    NSArray<MPSGraphTensor *> *results = dependentBlock();
    NSArray<MPSGraphOperation *> *added = [self _operationsFrom:start];
    for (MPSGraphOperation *op in added)
        [op _addControlDependencies:operations];
    // a result from before the block depends on the operations through an identity
    NSMutableArray *forwarded = [NSMutableArray arrayWithCapacity:results.count];
    for (MPSGraphTensor *tensor in results) {
        if (tensor.operation != nil && [added indexOfObjectIdenticalTo:tensor.operation] != NSNotFound) {
            [forwarded addObject:tensor];
            continue;
        }
        MPSGraphTensor *identity = [self _tensorWithKernel:"controlIdentity" inputs:@[ tensor ] attributes:nil name:name];
        [identity.operation _addControlDependencies:operations];
        [forwarded addObject:identity];
    }
    return forwarded;
}

- (NSArray<MPSGraphTensor *> *)ifWithPredicateTensor:(MPSGraphTensor *)predicateTensor
                                           thenBlock:(MPSGraphIfThenElseBlock)thenBlock
                                           elseBlock:(MPSGraphIfThenElseBlock)elseBlock
                                                name:(NSString *)name
{
    NSMutableArray *results = [NSMutableArray array];
    NSMutableArray *regions = [NSMutableArray array];
    for (int branch = 0; branch < 2; branch++) {
        MPSGraphIfThenElseBlock block = branch == 0 ? thenBlock : elseBlock;
        NSUInteger start = [self _operationCount];
        NSArray *values = block != nil ? block() : nil;
        [results addObject:values ?: @[]];
        MPSGraphRegionBuilder *region = [[MPSGraphRegionBuilder alloc] initWithOperations:[self _operationsFrom:start]
                                                                                  results:results.lastObject];
        dropBranchAssignments(region);
        [regions addObject:region];
        [region release];
    }
    NSArray *thenResults = results[0], *elseResults = results[1];
    NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
    NSMutableArray *types = [NSMutableArray array];
    if (thenResults.count != elseResults.count) {
        attributes[@"error"] = @"the two blocks of an if return different numbers of tensors";
    } else {
        for (NSUInteger i = 0; i < thenResults.count; i++) {
            if (((MPSGraphTensor *)thenResults[i]).dataType != ((MPSGraphTensor *)elseResults[i]).dataType)
                attributes[@"error"] = @"the two blocks of an if return different data types";
            [types addObject:mergeRecords(thenResults[i], elseResults[i])];
        }
    }
    attributes[@"resultTypes"] = types;
    attributes[@"then"] = regionRecord(@[], thenResults, regions[0]);
    attributes[@"else"] = regionRecord(@[], elseResults, regions[1]);
    return addControl(self, "if", @[ predicateTensor ], regions, attributes, name);
}

- (NSArray<MPSGraphTensor *> *)whileWithInitialInputs:(NSArray<MPSGraphTensor *> *)initialInputs
                                               before:(MPSGraphWhileBeforeBlock)before
                                                after:(MPSGraphWhileAfterBlock)after
                                                 name:(NSString *)name
{
    NSUInteger start = [self _operationCount];
    NSArray *beforeArguments = argumentsLike(self, initialInputs);
    NSMutableArray<MPSGraphTensor *> *forwarded = [NSMutableArray array];
    MPSGraphTensor *predicate = before(beforeArguments, forwarded);
    NSArray *beforeResults = [(predicate != nil ? @[ predicate ] : @[]) arrayByAddingObjectsFromArray:forwarded];
    MPSGraphRegionBuilder *beforeRegion =
        [[[MPSGraphRegionBuilder alloc] initWithOperations:[self _operationsFrom:start]
                                                   results:beforeResults] autorelease];

    start = [self _operationCount];
    NSArray *afterArguments = argumentsLike(self, forwarded);
    NSArray<MPSGraphTensor *> *yields = after(afterArguments) ?: @[];
    MPSGraphRegionBuilder *afterRegion =
        [[[MPSGraphRegionBuilder alloc] initWithOperations:[self _operationsFrom:start] results:yields] autorelease];

    NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
    if (predicate == nil)
        attributes[@"error"] = @"the before block of a while returned no predicate";
    else if (yields.count != initialInputs.count)
        attributes[@"error"] = @"the after block of a while must return as many tensors as the initial inputs";
    else {
        for (NSUInteger i = 0; i < yields.count; i++) {
            if (yields[i].dataType != initialInputs[i].dataType)
                attributes[@"error"] = @"the after block of a while changes a data type";
        }
    }
    NSMutableArray *types = [NSMutableArray array];
    for (MPSGraphTensor *tensor in forwarded)
        [types addObject:typeRecord(tensor)];
    attributes[@"resultTypes"] = types;
    attributes[@"initial"] = @(initialInputs.count);
    attributes[@"before"] = regionRecord(beforeArguments, beforeResults, beforeRegion);
    attributes[@"after"] = regionRecord(afterArguments, yields, afterRegion);
    return addControl(self, "while", initialInputs, @[ beforeRegion, afterRegion ], attributes, name);
}

- (NSArray<MPSGraphTensor *> *)_forLoopWithBounds:(NSArray<MPSGraphTensor *> *)bounds
                             initialBodyArguments:(NSArray<MPSGraphTensor *> *)initial
                                             body:(MPSGraphForLoopBodyBlock)body
                                             name:(NSString *)name
{
    NSUInteger start = [self _operationCount];
    MPSGraphTensor *index = argumentLike(self, bounds.firstObject);
    NSArray *arguments = argumentsLike(self, initial);
    NSArray<MPSGraphTensor *> *yields = body(index, arguments) ?: @[];
    MPSGraphRegionBuilder *region =
        [[[MPSGraphRegionBuilder alloc] initWithOperations:[self _operationsFrom:start] results:yields] autorelease];

    NSMutableDictionary *attributes = [NSMutableDictionary dictionary];
    NSMutableArray *types = [NSMutableArray array];
    if (yields.count != initial.count)
        attributes[@"error"] = @"the body of a for loop must return as many tensors as its iteration arguments";
    for (NSUInteger i = 0; i < initial.count; i++) {
        if (i < yields.count && yields[i].dataType != initial[i].dataType)
            attributes[@"error"] = @"the body of a for loop changes a data type";
        [types addObject:mergeRecords(initial[i], i < yields.count ? yields[i] : nil)];
    }
    attributes[@"resultTypes"] = types;
    attributes[@"bounds"] = @(bounds.count);
    attributes[@"body"] = regionRecord([@[ index ] arrayByAddingObjectsFromArray:arguments], yields, region);
    return addControl(self, "for", [bounds arrayByAddingObjectsFromArray:initial], @[ region ], attributes, name);
}

- (NSArray<MPSGraphTensor *> *)forLoopWithLowerBound:(MPSGraphTensor *)lowerBound
                                          upperBound:(MPSGraphTensor *)upperBound
                                                step:(MPSGraphTensor *)step
                                initialBodyArguments:(NSArray<MPSGraphTensor *> *)initialBodyArguments
                                                body:(MPSGraphForLoopBodyBlock)body
                                                name:(NSString *)name
{
    return [self _forLoopWithBounds:@[ lowerBound, upperBound, step ] initialBodyArguments:initialBodyArguments
                               body:body name:name];
}

- (NSArray<MPSGraphTensor *> *)forLoopWithNumberOfIterations:(MPSGraphTensor *)numberOfIterations
                                        initialBodyArguments:(NSArray<MPSGraphTensor *> *)initialBodyArguments
                                                        body:(MPSGraphForLoopBodyBlock)body
                                                        name:(NSString *)name
{
    return [self _forLoopWithBounds:@[ numberOfIterations ] initialBodyArguments:initialBodyArguments
                               body:body name:name];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

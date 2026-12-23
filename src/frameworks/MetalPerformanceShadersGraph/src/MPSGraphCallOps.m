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

// MPSGraphCallOps: calling another executable by symbol name. The executable is looked up in the
// callables map of the compilation descriptor (of the executable or of the run's execution
// descriptor) when the graph runs, and its operations are encoded in place of the call.

#import "MPSGraphKernel.h"
#import "MPSGraphRun.h"
#import <MetalPerformanceShadersGraph/MPSGraphCallOps.h>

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

@interface MPSGraphExecutable (MPSGraphCall)
- (void)_getGraph:(MPSGraph **)graph targetOperations:(NSArray **)targetOperations
      descriptor:(MPSGraphCompilationDescriptor **)descriptor;
@end

@implementation MPSGraphExecutable (MPSGraphCall)

- (void)_getGraph:(MPSGraph **)graph targetOperations:(NSArray **)targetOperations
      descriptor:(MPSGraphCompilationDescriptor **)descriptor
{
    @synchronized(self) {
        *graph = [[_graph retain] autorelease];
        *targetOperations = [[_targetOperations retain] autorelease];
        *descriptor = [[_compilationDescriptor retain] autorelease];
    }
}

@end

static BOOL inferCall(MPSGraphOperation *op, const MPSGraphTypeInfo *inputs, NSUInteger inputCount,
                      MPSGraphTypeList *outputs, NSError **error)
{
    for (NSDictionary *record in MPSGraphOperationAttributes(op)[@"resultTypes"]) {
        MPSGraphTypeInfo type = MPSGraphTypeFromShape((MPSDataType)[record[@"dataType"] unsignedIntValue],
                                                      record[@"shape"]);
        MPSGraphTypeListAppend(outputs, &type);
    }
    return YES;
}

static BOOL encodeCall(MPSGraphEncoder *encoder, MPSGraphOperation *op, const MPSGraphValue *inputs,
                       NSUInteger inputCount, const MPSGraphValue *outputs, NSUInteger outputCount, NSError **error)
{
    NSString *symbol = MPSGraphOperationAttributes(op)[@"symbol"];
    MPSGraphExecutable *executable = MPSGraphEncoderCallables(encoder)[symbol];
    if (executable == nil)
        return fail(error, MPSGraphMakeError(@"no callable named %@ in the compilation descriptor", symbol));
    MPSGraph *graph = nil;
    NSArray *targetOperations = nil;
    MPSGraphCompilationDescriptor *descriptor = nil;
    [executable _getGraph:&graph targetOperations:&targetOperations descriptor:&descriptor];
    if (graph == nil)
        return fail(error, MPSGraphMakeError(@"callable %@ has no graph to run", symbol));
    NSArray<MPSGraphTensor *> *feeds = [executable _inputTensors], *targets = [executable _outputTensors];
    if (feeds.count != inputCount || targets.count != outputCount)
        return fail(error, MPSGraphMakeError(@"callable %@ takes %lu inputs and returns %lu tensors, called with %lu and %lu",
                                             symbol, (unsigned long)feeds.count, (unsigned long)targets.count,
                                             (unsigned long)inputCount, (unsigned long)outputCount));
    for (NSUInteger i = 0; i < inputCount; i++) {
        if (inputs[i].type.dataType != feeds[i].dataType)
            return fail(error, MPSGraphMakeError(@"callable %@: input %lu has data type 0x%x, expected 0x%x", symbol,
                                                 (unsigned long)i, (unsigned)inputs[i].type.dataType,
                                                 (unsigned)feeds[i].dataType));
    }
    MPSGraphValue *results = calloc(outputCount ? outputCount : 1, sizeof(MPSGraphValue));
    BOOL ok = MPSGraphEncodeRegion(encoder, feeds, inputs, targets, targetOperations, results, YES,
                                   descriptor.callables, error);
    for (NSUInteger i = 0; ok && i < outputCount; i++) {
        if (results[i].type.dataType != outputs[i].type.dataType)
            ok = fail(error, MPSGraphMakeError(@"callable %@: output %lu has data type 0x%x, expected 0x%x", symbol,
                                               (unsigned long)i, (unsigned)results[i].type.dataType,
                                               (unsigned)outputs[i].type.dataType));
        else
            ((MPSGraphValue *)outputs)[i] = results[i];
    }
    free(results);
    return ok;
}

// The callee may assign variables, so a call runs as an operation with side effects does when it
// is a target.
static const MPSGraphKernel kCallKernels[] = {
    { "call", MPSGraphKernelDynamicOutputs | MPSGraphKernelSideEffect, inferCall, encodeCall, NULL, NULL },
};
MPSGRAPH_REGISTER_KERNELS(kCallKernels)

@implementation MPSGraph (MPSGraphCallOps)

- (NSArray<MPSGraphTensor *> *)callSymbolName:(NSString *)symbolName
                                 inputTensors:(NSArray<MPSGraphTensor *> *)inputTensors
                                  outputTypes:(NSArray<MPSGraphType *> *)outputTypes
                                         name:(NSString *)name
{
    NSMutableArray *types = [NSMutableArray arrayWithCapacity:outputTypes.count];
    for (MPSGraphType *type in outputTypes) {
        NSMutableDictionary *record = [NSMutableDictionary dictionary];
        if ([type isKindOfClass:[MPSGraphShapedType class]]) {
            MPSGraphShapedType *shaped = (MPSGraphShapedType *)type;
            record[@"dataType"] = @(shaped.dataType);
            if (shaped.shape != nil)
                record[@"shape"] = shaped.shape;
        }
        [types addObject:record];
    }
    NSDictionary *attributes = @{ @"symbol": symbolName ?: @"", @"resultTypes": types };
    MPSGraphOperation *op = [self _addOperationWithKernel:"call" inputs:inputTensors attributes:attributes name:name];
    return op.outputTensors;
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

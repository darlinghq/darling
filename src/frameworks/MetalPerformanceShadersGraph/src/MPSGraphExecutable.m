/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#import <MetalPerformanceShadersGraph/MPSGraphExecutable.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@implementation MPSGraphExecutable

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _options = MPSGraphOptionsDefault;
        _feedTensors = nil;
        _targetTensors = nil;
        _specializedDevice = nil;
        _specializedInputTypes = nil;
        _compilationDescriptor = nil;
    }
    return self;
}

- (instancetype)_initWithDevice:(MPSGraphDevice *)device
                    feedTensors:(NSArray<MPSGraphTensor *> *)feedTensors
                  targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
          compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    self = [self init];
    if (self != nil) {
        _specializedDevice = [device retain];
        _feedTensors = feedTensors != nil ? [feedTensors copy] : nil;
        _targetTensors = targetTensors != nil ? [targetTensors copy] : nil;
        _compilationDescriptor = [compilationDescriptor copy];
    }
    return self;
}

- (instancetype)initWithMPSGraphPackageAtURL:(NSURL *)mpsgraphPackageURL
                       compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    (void)mpsgraphPackageURL;
    return [self _initWithDevice:nil feedTensors:nil targetTensors:nil compilationDescriptor:compilationDescriptor];
}

- (instancetype)initWithCoreMLPackageAtURL:(NSURL *)coreMLPackageURL
                     compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    (void)coreMLPackageURL;
    return [self _initWithDevice:nil feedTensors:nil targetTensors:nil compilationDescriptor:compilationDescriptor];
}

- (void)dealloc
{
    [_feedTensors release];
    [_targetTensors release];
    [_specializedDevice release];
    [_specializedInputTypes release];
    [_compilationDescriptor release];
    [super dealloc];
}

- (MPSGraphOptions)options
{
    @synchronized(self) {
        return _options;
    }
}

- (void)setOptions:(MPSGraphOptions)options
{
    @synchronized(self) {
        _options = options;
    }
}

- (NSArray<MPSGraphTensor *> *)feedTensors
{
    @synchronized(self) {
        return [[_feedTensors retain] autorelease];
    }
}

- (NSArray<MPSGraphTensor *> *)targetTensors
{
    @synchronized(self) {
        return [[_targetTensors retain] autorelease];
    }
}

- (void)specializeWithDevice:(MPSGraphDevice *)device
                  inputTypes:(NSArray<MPSGraphType *> *)inputTypes
       compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    @synchronized(self) {
        if (device != _specializedDevice) {
            [_specializedDevice release];
            _specializedDevice = [device retain];
        }
        if (inputTypes != _specializedInputTypes) {
            [_specializedInputTypes release];
            _specializedInputTypes = inputTypes != nil ? [[NSArray alloc] initWithArray:inputTypes copyItems:YES] : nil;
        }
        if (compilationDescriptor != nil && compilationDescriptor != _compilationDescriptor) {
            [_compilationDescriptor release];
            _compilationDescriptor = [compilationDescriptor copy];
        }
    }
    MPSGraphCompilationCompletionHandler handler = compilationDescriptor.compilationCompletionHandler;
    if (handler != nil) {
        handler(self, nil);
    }
}

- (NSArray<MPSGraphShapedType *> *)getOutputTypesWithDevice:(MPSGraphDevice *)device
                                                 inputTypes:(NSArray<MPSGraphType *> *)inputTypes
                                      compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    [self specializeWithDevice:device inputTypes:inputTypes compilationDescriptor:compilationDescriptor];
    return [self getOutputTypesWithMPSGraph:nil
                                      feeds:[NSDictionary dictionary]
                              targetTensors:self.targetTensors ?: [NSArray array]
                           targetOperations:nil];
}

- (NSArray<MPSGraphShapedType *> *)getOutputTypesWithMPSGraph:(MPSGraph *)graph
                                                        feeds:(MPSGraphTensorShapedTypeDictionary *)feeds
                                                targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                             targetOperations:(NSArray<MPSGraphOperation *> *)targetOperations
{
    (void)graph;
    (void)targetOperations;
    NSArray<MPSGraphTensor *> *targets = targetTensors;
    if (targets == nil || [targets count] == 0) {
        targets = self.targetTensors;
    }
    NSMutableArray<MPSGraphShapedType *> *outputs = [NSMutableArray array];
    for (MPSGraphTensor *tensor in targets) {
        MPSGraphShapedType *feedType = feeds != nil ? [feeds objectForKey:tensor] : nil;
        if (feedType != nil && [feedType isKindOfClass:[MPSGraphShapedType class]]) {
            [outputs addObject:[[feedType copy] autorelease]];
        } else {
            MPSGraphShapedType *shapedType = [[[MPSGraphShapedType alloc] initWithShape:tensor.shape
                                                                               dataType:tensor.dataType] autorelease];
            [outputs addObject:shapedType];
        }
    }
    return [[outputs copy] autorelease];
}

- (NSArray<MPSGraphTensorData *> *)_executeWithResultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                        executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    NSArray<MPSGraphTensorData *> *results = nil;
    if (resultsArray != nil) {
        results = [[resultsArray copy] autorelease];
    } else {
        NSArray<MPSGraphTensor *> *targets = self.targetTensors;
        if (targets != nil && [targets count] > 0) {
            MPSGraphDevice *dev = nil;
            @synchronized(self) {
                dev = [[_specializedDevice retain] autorelease];
            }
            if (dev == nil) {
                dev = [MPSGraphDevice deviceWithMTLDevice:nil];
            }
            NSMutableArray<MPSGraphTensorData *> *generated = [NSMutableArray arrayWithCapacity:[targets count]];
            for (MPSGraphTensor *tensor in targets) {
                MPSGraphTensorData *td = [[[MPSGraphTensorData alloc] initWithDevice:dev
                                                                                data:[NSData data]
                                                                               shape:tensor.shape ?: [NSArray array]
                                                                            dataType:tensor.dataType] autorelease];
                [generated addObject:td];
            }
            results = [[generated copy] autorelease];
        } else {
            results = [NSArray array];
        }
    }

    if (executionDescriptor != nil) {
        MPSGraphExecutableScheduledHandler sched = executionDescriptor.scheduledHandler;
        if (sched != nil) {
            sched(results, nil);
        }
        MPSGraphExecutableCompletionHandler comp = executionDescriptor.completionHandler;
        if (comp != nil) {
            comp(results, nil);
        }
    }
    return results;
}

- (NSArray<MPSGraphTensorData *> *)runWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                              inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                             resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                      executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    (void)commandQueue;
    (void)inputsArray;
    return [self _executeWithResultsArray:resultsArray executionDescriptor:executionDescriptor];
}

- (NSArray<MPSGraphTensorData *> *)runAsyncWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                                   inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                                  resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                           executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    (void)commandQueue;
    (void)inputsArray;
    return [self _executeWithResultsArray:resultsArray executionDescriptor:executionDescriptor];
}

- (NSArray<MPSGraphTensorData *> *)encodeToCommandBuffer:(MPSCommandBuffer *)commandBuffer
                                             inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                            resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                     executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    (void)commandBuffer;
    (void)inputsArray;
    return [self _executeWithResultsArray:resultsArray executionDescriptor:executionDescriptor];
}

- (void)serializeToMPSGraphPackageAtURL:(NSURL *)url
                             descriptor:(MPSGraphExecutableSerializationDescriptor *)descriptor
{
    (void)url;
    (void)descriptor;
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

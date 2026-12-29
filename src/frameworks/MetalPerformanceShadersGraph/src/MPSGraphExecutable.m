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

#import "MPSGraphInternal.h"
#import "MPSGraphRun.h"

#include <string.h>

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

- (instancetype)_initWithPackageAtURL:(NSURL *)packageURL
                             isCoreML:(BOOL)isCoreML
                compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    if (packageURL == nil || ![packageURL isFileURL]) {
        [self release];
        return nil;
    }
    NSString *path = [packageURL path];
    NSFileManager *fm = [NSFileManager defaultManager];
    BOOL isDir = NO;
    if (path.length == 0 || ![fm fileExistsAtPath:path isDirectory:&isDir] || !isDir || ![fm isReadableFileAtPath:path]) {
        [self release];
        return nil;
    }
    NSArray<NSString *> *entries = [fm contentsOfDirectoryAtPath:path error:nil];
    if (entries == nil || [entries count] == 0) {
        [self release];
        return nil;
    }

    self = [self _initWithDevice:nil feedTensors:nil targetTensors:nil compilationDescriptor:compilationDescriptor];
    if (self != nil && !isCoreML) {
        NSError *error = nil;
        if (![self _readPackageAtPath:path error:&error]) {
            NSLog(@"MPSGraphExecutable: cannot load %@: %@", path, error.localizedDescription);
            [self release];
            return nil;
        }
    }
    return self;
}

- (instancetype)initWithMPSGraphPackageAtURL:(NSURL *)mpsgraphPackageURL
                       compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    return [self _initWithPackageAtURL:mpsgraphPackageURL isCoreML:NO compilationDescriptor:compilationDescriptor];
}

- (instancetype)initWithCoreMLPackageAtURL:(NSURL *)coreMLPackageURL
                     compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    return [self _initWithPackageAtURL:coreMLPackageURL isCoreML:YES compilationDescriptor:compilationDescriptor];
}

- (void)dealloc
{
    [_feedTensors release];
    [_targetTensors release];
    [_specializedDevice release];
    [_specializedInputTypes release];
    [_compilationDescriptor release];
    [_graph release];
    [_targetOperations release];
    [super dealloc];
}

- (void)_setGraph:(MPSGraph *)graph targetOperations:(NSArray<MPSGraphOperation *> *)targetOperations
{
    @synchronized(self) {
        [_graph release];
        _graph = [graph retain];
        [_targetOperations release];
        _targetOperations = [targetOperations copy];
    }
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
        // QUIRK: an executable loaded from a package reports no feed or target tensors, though it
        // runs. Evidence: black-box observation on macOS 27.3 arm64 (tier 2).
        // Test: test_quirk_loaded_package_reports_no_tensors.
        if (_loadedFromPackage)
            return nil;
        return [[_feedTensors retain] autorelease];
    }
}

- (NSArray<MPSGraphTensor *> *)targetTensors
{
    @synchronized(self) {
        // QUIRK: an executable loaded from a package reports no feed or target tensors, though it
        // runs. Evidence: black-box observation on macOS 27.3 arm64 (tier 2).
        // Test: test_quirk_loaded_package_reports_no_tensors.
        if (_loadedFromPackage)
            return nil;
        return [[_targetTensors retain] autorelease];
    }
}

- (NSArray<MPSGraphTensor *> *)_inputTensors
{
    @synchronized(self) {
        return [[_feedTensors retain] autorelease];
    }
}

- (NSArray<MPSGraphTensor *> *)_outputTensors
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
    (void)device;
    (void)compilationDescriptor;

    NSArray<MPSGraphTensor *> *feedsList = nil;
    NSArray<MPSGraphTensor *> *targets = nil;
    @synchronized(self) {
        feedsList = [[_feedTensors retain] autorelease];
        targets = [[_targetTensors retain] autorelease];
    }

    if (feedsList != nil && [feedsList count] > 0 && inputTypes != nil && [inputTypes count] != [feedsList count]) {
        return nil;
    }

    NSMutableDictionary<MPSGraphTensor *, MPSGraphShapedType *> *feedsMap = [NSMutableDictionary dictionary];
    if (feedsList != nil && inputTypes != nil) {
        NSUInteger count = [feedsList count] < [inputTypes count] ? [feedsList count] : [inputTypes count];
        for (NSUInteger i = 0; i < count; i++) {
            MPSGraphType *t = inputTypes[i];
            if ([t isKindOfClass:[MPSGraphShapedType class]]) {
                [feedsMap setObject:(MPSGraphShapedType *)t forKey:feedsList[i]];
            }
        }
    }

    return [self getOutputTypesWithMPSGraph:nil
                                      feeds:feedsMap
                              targetTensors:targets ?: [NSArray array]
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
        targets = [self _outputTensors];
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

- (NSError *)_executionNotImplementedError
{
    return [NSError errorWithDomain:@"MPSGraphErrorDomain"
                               code:-1
                           userInfo:@{NSLocalizedDescriptionKey:
                                          @"this MPSGraphExecutable was not compiled from a graph, and loading packages is not supported"}];
}

// Runs the graph the executable was compiled from: inputsArray follows feedTensors, results follow
// targetTensors (written into resultsArray when one is given).
- (NSArray<MPSGraphTensorData *> *)_runWithQueue:(id<MTLCommandQueue>)commandQueue
                                   commandBuffer:(id<MTLCommandBuffer>)commandBuffer
                                     inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                    resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                             executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
                                     synchronous:(BOOL)synchronous
{
    MPSGraph *graph;
    NSArray<MPSGraphTensor *> *feedTensors, *targetTensors;
    NSArray<MPSGraphOperation *> *targetOperations;
    @synchronized(self) {
        graph = [[_graph retain] autorelease];
        feedTensors = [[_feedTensors retain] autorelease];
        targetTensors = [[_targetTensors retain] autorelease];
        targetOperations = [[_targetOperations retain] autorelease];
    }
    MPSGraphExecutableScheduledHandler scheduled = executionDescriptor.scheduledHandler;
    MPSGraphExecutableCompletionHandler completed = executionDescriptor.completionHandler;

    NSError *error = nil;
    MPSGraphTensorDataDictionary *results = nil;
    if (graph == nil) {
        error = [self _executionNotImplementedError];
    } else if (inputsArray.count != feedTensors.count ||
               (resultsArray != nil && resultsArray.count != targetTensors.count)) {
        error = MPSGraphMakeError(@"executable takes %lu inputs and %lu results, given %lu and %lu",
                                  (unsigned long)feedTensors.count, (unsigned long)targetTensors.count,
                                  (unsigned long)inputsArray.count, (unsigned long)resultsArray.count);
    } else {
        NSDictionary *feeds = [NSDictionary dictionaryWithObjects:inputsArray ?: @[] forKeys:feedTensors ?: @[]];
        MPSGraphRunRequest request;
        memset(&request, 0, sizeof(request));
        request.feeds = feeds;
        request.targetOperations = targetOperations;
        if (resultsArray != nil)
            request.resultsDictionary = [NSDictionary dictionaryWithObjects:resultsArray forKeys:targetTensors];
        else
            request.targetTensors = targetTensors;
        request.commandQueue = commandQueue;
        request.commandBuffer = commandBuffer;
        request.waitUntilCompleted = synchronous || executionDescriptor.waitUntilCompleted;
        request.waitEvents = MPSGraphEventPairs([executionDescriptor _waitEvents]);
        request.signalEvents = MPSGraphEventPairs([executionDescriptor _signalEvents]);
        @synchronized(self) {
            request.callables = [[_compilationDescriptor.callables retain] autorelease];
        }
        if (scheduled != nil) {
            request.scheduledHandler = ^(MPSGraphTensorDataDictionary *dictionary, NSError *runError) {
                NSMutableArray *list = [NSMutableArray arrayWithCapacity:targetTensors.count];
                for (MPSGraphTensor *tensor in targetTensors)
                    [list addObject:dictionary[tensor] ?: (id)[NSNull null]];
                scheduled(list, runError);
            };
        }
        if (completed != nil) {
            request.completionHandler = ^(MPSGraphTensorDataDictionary *dictionary, NSError *runError) {
                NSMutableArray *list = [NSMutableArray arrayWithCapacity:targetTensors.count];
                for (MPSGraphTensor *tensor in targetTensors)
                    [list addObject:dictionary[tensor] ?: (id)[NSNull null]];
                completed(list, runError);
            };
        }
        results = MPSGraphRunGraph(graph, &request, &error);
    }

    if (results == nil) {
        if (synchronous)
            NSLog(@"MPSGraphExecutable: cannot run: %@", error.localizedDescription);
        if (scheduled != nil)
            scheduled(nil, error);
        if (completed != nil)
            completed(nil, error);
        return nil;
    }
    if (resultsArray != nil)
        return resultsArray;
    NSMutableArray<MPSGraphTensorData *> *list = [NSMutableArray arrayWithCapacity:targetTensors.count];
    for (MPSGraphTensor *tensor in targetTensors)
        [list addObject:results[tensor]];
    return list;
}

- (NSArray<MPSGraphTensorData *> *)runWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                              inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                             resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                      executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    return [self _runWithQueue:commandQueue commandBuffer:nil inputsArray:inputsArray resultsArray:resultsArray
           executionDescriptor:executionDescriptor synchronous:YES];
}

- (NSArray<MPSGraphTensorData *> *)runAsyncWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                                   inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                                  resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                           executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    return [self _runWithQueue:commandQueue commandBuffer:nil inputsArray:inputsArray resultsArray:resultsArray
           executionDescriptor:executionDescriptor synchronous:NO];
}

- (NSArray<MPSGraphTensorData *> *)encodeToCommandBuffer:(MPSCommandBuffer *)commandBuffer
                                             inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                            resultsArray:(NSArray<MPSGraphTensorData *> *)resultsArray
                                     executionDescriptor:(MPSGraphExecutableExecutionDescriptor *)executionDescriptor
{
    return [self _runWithQueue:nil commandBuffer:(id<MTLCommandBuffer>)commandBuffer inputsArray:inputsArray
                  resultsArray:resultsArray executionDescriptor:executionDescriptor synchronous:NO];
}

- (void)serializeToMPSGraphPackageAtURL:(NSURL *)url
                             descriptor:(MPSGraphExecutableSerializationDescriptor *)descriptor
{
    if (url == nil || ![url isFileURL]) {
        return;
    }
    NSString *path = [url path];
    if (path.length == 0) {
        return;
    }
    // a package holds one graph: with or without descriptor.append an existing one is replaced
    NSError *error = nil;
    if (![self _writePackageAtPath:path error:&error]) {
        NSLog(@"MPSGraphExecutable: cannot save %@: %@", path, error.localizedDescription);
    }
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

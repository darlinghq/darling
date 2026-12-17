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

    MPSGraphOptions loadedOptions = MPSGraphOptionsDefault;
    if (!isCoreML) {
        NSString *manifestPath = [path stringByAppendingPathComponent:@"manifest.plist"];
        if ([fm fileExistsAtPath:manifestPath]) {
            NSDictionary *manifest = [NSDictionary dictionaryWithContentsOfFile:manifestPath];
            if (manifest == nil) {
                [self release];
                return nil;
            }
            id optVal = [manifest objectForKey:@"options"];
            if ([optVal isKindOfClass:[NSNumber class]]) {
                loadedOptions = (MPSGraphOptions)[(NSNumber *)optVal unsignedLongLongValue];
            }
        }
    }

    self = [self _initWithDevice:nil feedTensors:nil targetTensors:nil compilationDescriptor:compilationDescriptor];
    if (self != nil) {
        _options = loadedOptions;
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
                MPSShape *shape = tensor.shape ?: [NSArray array];
                NSUInteger byteCount = 0;
                if (!MPSGraphByteSizeForShapeAndDataType(shape, tensor.dataType, &byteCount)) {
                    continue;
                }
                NSMutableData *bufferData = [NSMutableData dataWithLength:byteCount];
                MPSGraphTensorData *td = [[[MPSGraphTensorData alloc] initWithDevice:dev
                                                                                data:bufferData
                                                                               shape:shape
                                                                            dataType:tensor.dataType] autorelease];
                if (td != nil) {
                    [generated addObject:td];
                }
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
    if (url == nil || ![url isFileURL]) {
        return;
    }
    NSString *path = [url path];
    if (path.length == 0) {
        return;
    }
    NSFileManager *fm = [NSFileManager defaultManager];
    if (![fm createDirectoryAtPath:path withIntermediateDirectories:YES attributes:nil error:nil]) {
        return;
    }
    NSDictionary *manifest = @{
        @"options": @(self.options),
        @"append": @(descriptor != nil ? descriptor.append : NO),
        @"deploymentPlatform": @(descriptor != nil ? descriptor.deploymentPlatform : MPSGraphDeploymentPlatformMacOS),
        @"minimumDeploymentTarget": (descriptor != nil && descriptor.minimumDeploymentTarget != nil) ? descriptor.minimumDeploymentTarget : @"",
    };
    NSString *manifestPath = [path stringByAppendingPathComponent:@"manifest.plist"];
    [manifest writeToFile:manifestPath atomically:YES];
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

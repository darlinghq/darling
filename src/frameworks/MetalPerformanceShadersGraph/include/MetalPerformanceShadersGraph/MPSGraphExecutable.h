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

#ifndef MPSGraphExecutable_h
#define MPSGraphExecutable_h

#import <MetalPerformanceShadersGraph/MPSGraph.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

typedef void (^MPSGraphExecutableCompletionHandler)(NSArray<MPSGraphTensorData *> * _Nullable results,
                                                    NSError * _Nullable error);
typedef void (^MPSGraphExecutableScheduledHandler)(NSArray<MPSGraphTensorData *> * _Nullable results,
                                                   NSError * _Nullable error);

MPS_CLASS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphExecutableExecutionDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphExecutableScheduledHandler _scheduledHandler;
    MPSGraphExecutableCompletionHandler _completionHandler;
    BOOL _waitUntilCompleted;
    NSMutableArray *_waitEvents;
    NSMutableArray *_signalEvents;
}

@property (readwrite, atomic, copy, nullable) MPSGraphExecutableScheduledHandler scheduledHandler;
@property (readwrite, atomic, copy, nullable) MPSGraphExecutableCompletionHandler completionHandler;
@property (readwrite, atomic) BOOL waitUntilCompleted;

- (void)waitForEvent:(id<MTLSharedEvent>)event value:(uint64_t)value MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (void)signalEvent:(id<MTLSharedEvent>)event
   atExecutionEvent:(MPSGraphExecutionStage)executionStage
              value:(uint64_t)value MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

@end

MPS_CLASS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphExecutableDescriptor : MPSGraphObject <NSCopying>
{
@private
    NSUInteger _compilerOptions;
    MPSGraphCompilationDescriptor *_compilationDescriptor;
    NSUInteger _variableFetchSyncFlags;
    BOOL _waitForCompilationCompletion;
    MPSGraphExecutableCompletionHandler _completionHandler;
    MPSGraphExecutableScheduledHandler _scheduledHandler;
    BOOL _preferSynchronousExecution;
}

@property (readwrite, nonatomic) NSUInteger compilerOptions;
@property (readwrite, atomic, copy, nullable) MPSGraphCompilationDescriptor *compilationDescriptor;
@property (readwrite, nonatomic) NSUInteger variableFetchSyncFlags;
@property (readwrite, nonatomic) BOOL waitForCompilationCompletion;
@property (readwrite, atomic, copy, nullable) MPSGraphExecutableCompletionHandler completionHandler;
@property (readwrite, atomic, copy, nullable) MPSGraphExecutableScheduledHandler scheduledHandler;
@property (readwrite, nonatomic) BOOL preferSynchronousExecution;

@end

typedef NS_ENUM(uint64_t, MPSGraphDeploymentPlatform) {
    MPSGraphDeploymentPlatformMacOS = 0L,
    MPSGraphDeploymentPlatformIOS = 1L,
    MPSGraphDeploymentPlatformTvOS = 2L,
    MPSGraphDeploymentPlatformVisionOS = 3L,
};

MPS_CLASS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0))
@interface MPSGraphExecutableSerializationDescriptor : MPSGraphObject
{
@private
    BOOL _append;
    MPSGraphDeploymentPlatform _deploymentPlatform;
    NSString *_minimumDeploymentTarget;
}

@property (readwrite, atomic) BOOL append;
@property (readwrite, atomic) MPSGraphDeploymentPlatform deploymentPlatform;
@property (readwrite, atomic, copy, nullable) NSString *minimumDeploymentTarget;

@end

MPS_CLASS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphExecutable : MPSGraphObject
{
@private
    MPSGraphOptions _options;
    NSArray<MPSGraphTensor *> *_feedTensors;
    NSArray<MPSGraphTensor *> *_targetTensors;
    BOOL _loadedFromPackage;
    MPSGraphDevice *_specializedDevice;
    NSArray<MPSGraphType *> *_specializedInputTypes;
    MPSGraphCompilationDescriptor *_compilationDescriptor;
    MPSGraph *_graph;
    NSArray<MPSGraphOperation *> *_targetOperations;
}

@property (readwrite, atomic) MPSGraphOptions options;
@property (readonly, atomic, nullable) NSArray<MPSGraphTensor *> *feedTensors;
@property (readonly, atomic, nullable) NSArray<MPSGraphTensor *> *targetTensors;

- (void)specializeWithDevice:(MPSGraphDevice * _Nullable)device
                  inputTypes:(NSArray<MPSGraphType *> *)inputTypes
       compilationDescriptor:(MPSGraphCompilationDescriptor * _Nullable)compilationDescriptor;

- (NSArray<MPSGraphShapedType *> * _Nullable)getOutputTypesWithDevice:(MPSGraphDevice * _Nullable)device
                                                           inputTypes:(NSArray<MPSGraphType *> *)inputTypes
                                                compilationDescriptor:(MPSGraphCompilationDescriptor * _Nullable)compilationDescriptor MPS_AVAILABLE_STARTING(macos(13.2), ios(16.3), tvos(16.3));

- (NSArray<MPSGraphShapedType *> * _Nullable)getOutputTypesWithMPSGraph:(MPSGraph * _Nullable)graph
                                                                feeds:(MPSGraphTensorShapedTypeDictionary *)feeds
                                                        targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                                     targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations;

- (NSArray<MPSGraphTensorData *> * _Nullable)runWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                              inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                             resultsArray:(NSArray<MPSGraphTensorData *> * _Nullable)resultsArray
                                      executionDescriptor:(MPSGraphExecutableExecutionDescriptor * _Nullable)executionDescriptor;

- (NSArray<MPSGraphTensorData *> * _Nullable)runAsyncWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                                   inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                                  resultsArray:(NSArray<MPSGraphTensorData *> * _Nullable)resultsArray
                                           executionDescriptor:(MPSGraphExecutableExecutionDescriptor * _Nullable)executionDescriptor;

- (NSArray<MPSGraphTensorData *> * _Nullable)encodeToCommandBuffer:(MPSCommandBuffer *)commandBuffer
                                             inputsArray:(NSArray<MPSGraphTensorData *> *)inputsArray
                                            resultsArray:(NSArray<MPSGraphTensorData *> * _Nullable)resultsArray
                                     executionDescriptor:(MPSGraphExecutableExecutionDescriptor * _Nullable)executionDescriptor;

- (void)serializeToMPSGraphPackageAtURL:(NSURL *)url
                             descriptor:(MPSGraphExecutableSerializationDescriptor * _Nullable)descriptor MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (instancetype)initWithMPSGraphPackageAtURL:(NSURL *)mpsgraphPackageURL
                       compilationDescriptor:(MPSGraphCompilationDescriptor * _Nullable)compilationDescriptor MPS_AVAILABLE_STARTING(macos(14.0), ios(17.0), tvos(17.0));

- (instancetype)initWithCoreMLPackageAtURL:(NSURL *)coreMLPackageURL
                     compilationDescriptor:(MPSGraphCompilationDescriptor * _Nullable)compilationDescriptor MPS_AVAILABLE_STARTING(macos(15.0), ios(18.0), tvos(18.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraphExecutable_h */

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

#ifndef MPSGraph_h
#define MPSGraph_h

#import <MetalPerformanceShadersGraph/MPSGraphCore.h>
#import <MetalPerformanceShadersGraph/MPSGraphDevice.h>
#import <MetalPerformanceShadersGraph/MPSGraphTensor.h>
#import <MetalPerformanceShadersGraph/MPSGraphTensorData.h>
#import <MetalPerformanceShadersGraph/MPSGraphOperation.h>

NS_ASSUME_NONNULL_BEGIN

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@class MPSGraphExecutable;

typedef NS_ENUM(uint64_t, MPSGraphOptions) {
    MPSGraphOptionsNone = 0,
    MPSGraphOptionsSynchronizeResults = 1L,
    MPSGraphOptionsVerbose = 2L,
    MPSGraphOptionsDefault = MPSGraphOptionsSynchronizeResults,
};

typedef NS_ENUM(uint64_t, MPSGraphOptimization) {
    MPSGraphOptimizationLevel0 = 0,
    MPSGraphOptimizationLevel1 = 1L,
};

typedef NS_ENUM(uint64_t, MPSGraphOptimizationProfile) {
    MPSGraphOptimizationProfilePerformance = 0,
    MPSGraphOptimizationProfilePowerEfficiency = 1L,
};

typedef NS_ENUM(uint64_t, MPSGraphExecutionStage) {
    MPSGraphExecutionStageCompleted = 0L,
};

typedef NS_OPTIONS(NSUInteger, MPSGraphReducedPrecisionFastMath) {
    MPSGraphReducedPrecisionFastMathNone = 0,
    MPSGraphReducedPrecisionFastMathAllowFP16Conv2DWinogradTransformIntermediate = 1 << 1,
    MPSGraphReducedPrecisionFastMathAllowFP16Intermediates = MPSGraphReducedPrecisionFastMathAllowFP16Conv2DWinogradTransformIntermediate,
    MPSGraphReducedPrecisionFastMathAllowConvertingOperandsFromFP32ToFP19 = 1 << 2,
    MPSGraphReducedPrecisionFastMathDefault = MPSGraphReducedPrecisionFastMathNone,
};

typedef NSDictionary<MPSGraphTensor *, MPSGraphTensorData *> MPSGraphTensorDataDictionary;
typedef NSDictionary<MPSGraphTensor *, MPSGraphShapedType *> MPSGraphTensorShapedTypeDictionary;

typedef void (^MPSGraphCompletionHandler)(MPSGraphTensorDataDictionary *resultsDictionary,
                                          NSError * _Nullable error);
typedef void (^MPSGraphScheduledHandler)(MPSGraphTensorDataDictionary *resultsDictionary,
                                         NSError * _Nullable error);
typedef void (^MPSGraphCompilationCompletionHandler)(MPSGraphExecutable *executable,
                                                     NSError * _Nullable error);
typedef NSDictionary<NSString *, MPSGraphExecutable *> MPSGraphCallableMap;

MPS_CLASS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0))
@interface MPSGraphCompilationDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphOptimization _optimizationLevel;
    BOOL _waitForCompilationCompletion;
    MPSGraphCompilationCompletionHandler _compilationCompletionHandler;
    dispatch_queue_t _dispatchQueue;
    MPSGraphOptimizationProfile _optimizationProfile;
    MPSGraphCallableMap *_callables;
    MPSGraphReducedPrecisionFastMath _reducedPrecisionFastMath;
    BOOL _typeInferenceDisabled;
}

- (void)disableTypeInference;

@property (readwrite, nonatomic) MPSGraphOptimization optimizationLevel MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));
@property (readwrite, nonatomic) BOOL waitForCompilationCompletion MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
@property (readwrite, atomic, copy, nullable) MPSGraphCompilationCompletionHandler compilationCompletionHandler MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
@property (readwrite, atomic, retain, nullable) dispatch_queue_t dispatchQueue MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
@property (readwrite, nonatomic) MPSGraphOptimizationProfile optimizationProfile MPS_AVAILABLE_STARTING_BUT_DEPRECATED("MPSGraph will automatically provide the best performance and power efficiency with MPSGraphOptimizationLevel1.", macos(12.3, 14.0), ios(15.4, 17.0), tvos(15.4, 17.0));
@property (readwrite, atomic, copy, nullable) MPSGraphCallableMap *callables MPS_AVAILABLE_STARTING(macos(14.1), ios(17.1), tvos(17.1));
@property (readwrite, atomic) MPSGraphReducedPrecisionFastMath reducedPrecisionFastMath MPS_AVAILABLE_STARTING(macos(26.0), ios(26.0));

@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraphExecutionDescriptor : MPSGraphObject <NSCopying>
{
@private
    MPSGraphScheduledHandler _scheduledHandler;
    MPSGraphCompletionHandler _completionHandler;
    BOOL _waitUntilCompleted;
    MPSGraphCompilationDescriptor *_compilationDescriptor;
    NSMutableArray *_waitEvents;
    NSMutableArray *_signalEvents;
}

@property (readwrite, atomic, copy, nullable) MPSGraphScheduledHandler scheduledHandler;
@property (readwrite, atomic, copy, nullable) MPSGraphCompletionHandler completionHandler;
@property (readwrite, atomic) BOOL waitUntilCompleted;
@property (readwrite, atomic, copy, nullable) MPSGraphCompilationDescriptor *compilationDescriptor MPS_AVAILABLE_STARTING(macos(12.3), ios(15.4), tvos(15.4));

- (void)waitForEvent:(id<MTLSharedEvent>)event value:(uint64_t)value MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));
- (void)signalEvent:(id<MTLSharedEvent>)event
   atExecutionEvent:(MPSGraphExecutionStage)executionStage
              value:(uint64_t)value MPS_AVAILABLE_STARTING(macos(13.0), ios(16.0), tvos(16.0));

@end

MPS_CLASS_AVAILABLE_STARTING(macos(11.0), ios(14.0), tvos(14.0))
@interface MPSGraph : MPSGraphObject
{
@private
    MPSGraphOptions _options;
    NSMutableArray<MPSGraphTensor *> *_placeholderTensors;
    NSMutableArray<MPSGraphOperation *> *_operations;
    NSMutableDictionary *_commandQueues;
}

@property (readwrite, atomic) MPSGraphOptions options;
@property (readonly, nonnull, nonatomic) NSArray<MPSGraphTensor *> *placeholderTensors;

+ (instancetype)new;
- (instancetype)init;

- (MPSGraphTensorDataDictionary *)runWithFeeds:(MPSGraphTensorDataDictionary *)feeds
                                 targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                              targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations;

- (MPSGraphTensorDataDictionary *)runWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                                   feeds:(MPSGraphTensorDataDictionary *)feeds
                                           targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                        targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations;

- (void)runWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                         feeds:(MPSGraphTensorDataDictionary *)feeds
              targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
             resultsDictionary:(MPSGraphTensorDataDictionary *)resultsDictionary;

- (MPSGraphTensorDataDictionary *)runAsyncWithFeeds:(MPSGraphTensorDataDictionary *)feeds
                                      targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                   targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
                                executionDescriptor:(MPSGraphExecutionDescriptor * _Nullable)executionDescriptor;

- (MPSGraphTensorDataDictionary *)runAsyncWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                                                        feeds:(MPSGraphTensorDataDictionary *)feeds
                                                targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                             targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
                                          executionDescriptor:(MPSGraphExecutionDescriptor * _Nullable)executionDescriptor;

- (void)runAsyncWithMTLCommandQueue:(id<MTLCommandQueue>)commandQueue
                              feeds:(MPSGraphTensorDataDictionary *)feeds
                   targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
                  resultsDictionary:(MPSGraphTensorDataDictionary *)resultsDictionary
                executionDescriptor:(MPSGraphExecutionDescriptor * _Nullable)executionDescriptor;

- (MPSGraphTensorDataDictionary *)encodeToCommandBuffer:(MPSCommandBuffer *)commandBuffer
                                                  feeds:(MPSGraphTensorDataDictionary *)feeds
                                          targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                                       targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
                                    executionDescriptor:(MPSGraphExecutionDescriptor * _Nullable)executionDescriptor;

- (void)encodeToCommandBuffer:(MPSCommandBuffer *)commandBuffer
                        feeds:(MPSGraphTensorDataDictionary *)feeds
             targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
            resultsDictionary:(MPSGraphTensorDataDictionary *)resultsDictionary
          executionDescriptor:(MPSGraphExecutionDescriptor * _Nullable)executionDescriptor;

- (MPSGraphExecutable *)compileWithDevice:(MPSGraphDevice * _Nullable)device
                                    feeds:(MPSGraphTensorShapedTypeDictionary *)feeds
                            targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                         targetOperations:(NSArray<MPSGraphOperation *> * _Nullable)targetOperations
                    compilationDescriptor:(MPSGraphCompilationDescriptor * _Nullable)compilationDescriptor MPS_AVAILABLE_STARTING(macos(12.0), ios(15.0), tvos(15.0));

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

NS_ASSUME_NONNULL_END

#endif /* MPSGraph_h */

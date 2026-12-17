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

#import <MetalPerformanceShadersGraph/MPSGraph.h>
#import <MetalPerformanceShadersGraph/MPSGraphExecutable.h>

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#endif

@interface MPSGraphExecutable (MPSGraphInternal)
- (instancetype)_initWithDevice:(MPSGraphDevice *)device
                    feedTensors:(NSArray<MPSGraphTensor *> *)feedTensors
                  targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
          compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor;
@end

#if !OS_OBJECT_USE_OBJC
@interface _MPSGraphDispatchQueueGuard : NSObject
{
@private
    dispatch_queue_t _queue;
}
+ (void)retainUntilAutorelease:(dispatch_queue_t)queue;
@end

@implementation _MPSGraphDispatchQueueGuard
+ (void)retainUntilAutorelease:(dispatch_queue_t)queue
{
    if (queue != NULL) {
        _MPSGraphDispatchQueueGuard *guard = [[self alloc] init];
        if (guard != nil) {
            dispatch_retain(queue);
            guard->_queue = queue;
            [guard autorelease];
        }
    }
}

- (void)dealloc
{
    if (_queue != NULL) {
        dispatch_release(_queue);
    }
    [super dealloc];
}
@end
#endif

@implementation MPSGraphCompilationDescriptor

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _optimizationLevel = MPSGraphOptimizationLevel1;
        _waitForCompilationCompletion = NO;
        _compilationCompletionHandler = nil;
        _dispatchQueue = NULL;
        _optimizationProfile = MPSGraphOptimizationProfilePerformance;
        _callables = nil;
        _reducedPrecisionFastMath = MPSGraphReducedPrecisionFastMathDefault;
        _typeInferenceDisabled = NO;
    }
    return self;
}

- (void)dealloc
{
    [_compilationCompletionHandler release];
    if (_dispatchQueue != NULL) {
        dispatch_release(_dispatchQueue);
    }
    [_callables release];
    [super dealloc];
}

- (void)disableTypeInference
{
    @synchronized(self) {
        _typeInferenceDisabled = YES;
    }
}

- (MPSGraphOptimization)optimizationLevel
{
    return _optimizationLevel;
}

- (void)setOptimizationLevel:(MPSGraphOptimization)optimizationLevel
{
    _optimizationLevel = optimizationLevel;
}

- (BOOL)waitForCompilationCompletion
{
    return _waitForCompilationCompletion;
}

- (void)setWaitForCompilationCompletion:(BOOL)waitForCompilationCompletion
{
    _waitForCompilationCompletion = waitForCompilationCompletion;
}

- (MPSGraphCompilationCompletionHandler)compilationCompletionHandler
{
    @synchronized(self) {
        return [[_compilationCompletionHandler copy] autorelease];
    }
}

- (void)setCompilationCompletionHandler:(MPSGraphCompilationCompletionHandler)compilationCompletionHandler
{
    @synchronized(self) {
        if (_compilationCompletionHandler != compilationCompletionHandler) {
            [_compilationCompletionHandler release];
            _compilationCompletionHandler = [compilationCompletionHandler copy];
        }
    }
}

- (dispatch_queue_t)dispatchQueue
{
    @synchronized(self) {
        if (_dispatchQueue == NULL) {
            return NULL;
        }
#if OS_OBJECT_USE_OBJC
        return (dispatch_queue_t)[[(id)_dispatchQueue retain] autorelease];
#else
        [_MPSGraphDispatchQueueGuard retainUntilAutorelease:_dispatchQueue];
        return _dispatchQueue;
#endif
    }
}

- (void)setDispatchQueue:(dispatch_queue_t)dispatchQueue
{
    dispatch_queue_t oldQueue = NULL;
    @synchronized(self) {
        if (_dispatchQueue != dispatchQueue) {
            if (dispatchQueue != NULL) {
                dispatch_retain(dispatchQueue);
            }
            oldQueue = _dispatchQueue;
            _dispatchQueue = dispatchQueue;
        }
    }
    if (oldQueue != NULL) {
        dispatch_release(oldQueue);
    }
}

- (MPSGraphOptimizationProfile)optimizationProfile
{
    return _optimizationProfile;
}

- (void)setOptimizationProfile:(MPSGraphOptimizationProfile)optimizationProfile
{
    _optimizationProfile = optimizationProfile;
}

- (MPSGraphCallableMap *)callables
{
    @synchronized(self) {
        return [[_callables retain] autorelease];
    }
}

- (void)setCallables:(MPSGraphCallableMap *)callables
{
    @synchronized(self) {
        if (_callables != callables) {
            [_callables release];
            _callables = [callables copy];
        }
    }
}

- (MPSGraphReducedPrecisionFastMath)reducedPrecisionFastMath
{
    @synchronized(self) {
        return _reducedPrecisionFastMath;
    }
}

- (void)setReducedPrecisionFastMath:(MPSGraphReducedPrecisionFastMath)reducedPrecisionFastMath
{
    @synchronized(self) {
        _reducedPrecisionFastMath = reducedPrecisionFastMath;
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphCompilationDescriptor *copy = [[[self class] allocWithZone:zone] init];
    if (copy != nil) {
        @synchronized(self) {
            copy->_optimizationLevel = _optimizationLevel;
            copy->_waitForCompilationCompletion = _waitForCompilationCompletion;
            copy->_compilationCompletionHandler = [_compilationCompletionHandler copy];
            if (_dispatchQueue != NULL) {
                dispatch_retain(_dispatchQueue);
            }
            copy->_dispatchQueue = _dispatchQueue;
            copy->_optimizationProfile = _optimizationProfile;
            copy->_callables = [_callables copy];
            copy->_reducedPrecisionFastMath = _reducedPrecisionFastMath;
            copy->_typeInferenceDisabled = _typeInferenceDisabled;
        }
    }
    return copy;
}

@end

@implementation MPSGraphExecutionDescriptor

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _scheduledHandler = nil;
        _completionHandler = nil;
        _waitUntilCompleted = NO;
        _compilationDescriptor = nil;
        _waitEvents = [[NSMutableArray alloc] init];
        _signalEvents = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_scheduledHandler release];
    [_completionHandler release];
    [_compilationDescriptor release];
    [_waitEvents release];
    [_signalEvents release];
    [super dealloc];
}

- (MPSGraphScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        return [[_scheduledHandler copy] autorelease];
    }
}

- (void)setScheduledHandler:(MPSGraphScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        if (_scheduledHandler != scheduledHandler) {
            [_scheduledHandler release];
            _scheduledHandler = [scheduledHandler copy];
        }
    }
}

- (MPSGraphCompletionHandler)completionHandler
{
    @synchronized(self) {
        return [[_completionHandler copy] autorelease];
    }
}

- (void)setCompletionHandler:(MPSGraphCompletionHandler)completionHandler
{
    @synchronized(self) {
        if (_completionHandler != completionHandler) {
            [_completionHandler release];
            _completionHandler = [completionHandler copy];
        }
    }
}

- (BOOL)waitUntilCompleted
{
    @synchronized(self) {
        return _waitUntilCompleted;
    }
}

- (void)setWaitUntilCompleted:(BOOL)waitUntilCompleted
{
    @synchronized(self) {
        _waitUntilCompleted = waitUntilCompleted;
    }
}

- (MPSGraphCompilationDescriptor *)compilationDescriptor
{
    @synchronized(self) {
        return [[_compilationDescriptor copy] autorelease];
    }
}

- (void)setCompilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    @synchronized(self) {
        if (_compilationDescriptor != compilationDescriptor) {
            [_compilationDescriptor release];
            _compilationDescriptor = [compilationDescriptor copy];
        }
    }
}

- (void)waitForEvent:(id<MTLSharedEvent>)event value:(uint64_t)value
{
    if (event == nil) {
        return;
    }
    @synchronized(self) {
        [_waitEvents addObject:@{ @"event": event, @"value": @(value) }];
    }
}

- (void)signalEvent:(id<MTLSharedEvent>)event
   atExecutionEvent:(MPSGraphExecutionStage)executionStage
              value:(uint64_t)value
{
    if (event == nil) {
        return;
    }
    @synchronized(self) {
        [_signalEvents addObject:@{
            @"event": event,
            @"stage": @(executionStage),
            @"value": @(value),
        }];
    }
}

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphExecutionDescriptor *copy = [[[self class] allocWithZone:zone] init];
    if (copy != nil) {
        @synchronized(self) {
            copy->_scheduledHandler = [_scheduledHandler copy];
            copy->_completionHandler = [_completionHandler copy];
            copy->_waitUntilCompleted = _waitUntilCompleted;
            copy->_compilationDescriptor = [_compilationDescriptor copy];
            [copy->_waitEvents addObjectsFromArray:_waitEvents];
            [copy->_signalEvents addObjectsFromArray:_signalEvents];
        }
    }
    return copy;
}

@end

@implementation MPSGraph

+ (instancetype)new
{
    return [[self alloc] init];
}

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _options = MPSGraphOptionsDefault;
        _placeholderTensors = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_placeholderTensors release];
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

- (NSArray<MPSGraphTensor *> *)placeholderTensors
{
    return [[_placeholderTensors copy] autorelease];
}

- (MPSGraphExecutable *)compileWithDevice:(MPSGraphDevice *)device
                                    feeds:(MPSGraphTensorShapedTypeDictionary *)feeds
                            targetTensors:(NSArray<MPSGraphTensor *> *)targetTensors
                         targetOperations:(NSArray<MPSGraphOperation *> *)targetOperations
                    compilationDescriptor:(MPSGraphCompilationDescriptor *)compilationDescriptor
{
    (void)targetOperations;
    NSArray<MPSGraphTensor *> *feedTensors = feeds != nil ? [feeds allKeys] : [NSArray array];
    MPSGraphExecutable *executable = [[[MPSGraphExecutable alloc] _initWithDevice:device
                                                                      feedTensors:feedTensors
                                                                    targetTensors:targetTensors
                                                            compilationDescriptor:compilationDescriptor] autorelease];
    MPSGraphCompilationCompletionHandler handler = compilationDescriptor.compilationCompletionHandler;
    if (handler != nil) {
        handler(executable, nil);
    }
    return executable;
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

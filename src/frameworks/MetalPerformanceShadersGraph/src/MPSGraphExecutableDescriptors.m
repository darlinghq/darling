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

@implementation MPSGraphExecutableExecutionDescriptor

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _scheduledHandler = nil;
        _completionHandler = nil;
        _waitUntilCompleted = NO;
        _waitEvents = [[NSMutableArray alloc] init];
        _signalEvents = [[NSMutableArray alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [_scheduledHandler release];
    [_completionHandler release];
    [_waitEvents release];
    [_signalEvents release];
    [super dealloc];
}

- (MPSGraphExecutableScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        return [[_scheduledHandler copy] autorelease];
    }
}

- (void)setScheduledHandler:(MPSGraphExecutableScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        if (_scheduledHandler != scheduledHandler) {
            [_scheduledHandler release];
            _scheduledHandler = [scheduledHandler copy];
        }
    }
}

- (MPSGraphExecutableCompletionHandler)completionHandler
{
    @synchronized(self) {
        return [[_completionHandler copy] autorelease];
    }
}

- (void)setCompletionHandler:(MPSGraphExecutableCompletionHandler)completionHandler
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
    MPSGraphExecutableExecutionDescriptor *copy = [[[self class] allocWithZone:zone] init];
    if (copy != nil) {
        @synchronized(self) {
            copy->_scheduledHandler = [_scheduledHandler copy];
            copy->_completionHandler = [_completionHandler copy];
            copy->_waitUntilCompleted = _waitUntilCompleted;
            [copy->_waitEvents addObjectsFromArray:_waitEvents];
            [copy->_signalEvents addObjectsFromArray:_signalEvents];
        }
    }
    return copy;
}

@end

@implementation MPSGraphExecutableDescriptor

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _compilerOptions = 0;
        _compilationDescriptor = nil;
        _variableFetchSyncFlags = 0;
        _waitForCompilationCompletion = NO;
        _completionHandler = nil;
        _scheduledHandler = nil;
        _preferSynchronousExecution = NO;
    }
    return self;
}

- (void)dealloc
{
    [_compilationDescriptor release];
    [_completionHandler release];
    [_scheduledHandler release];
    [super dealloc];
}

- (NSUInteger)compilerOptions
{
    return _compilerOptions;
}

- (void)setCompilerOptions:(NSUInteger)compilerOptions
{
    _compilerOptions = compilerOptions;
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

- (NSUInteger)variableFetchSyncFlags
{
    return _variableFetchSyncFlags;
}

- (void)setVariableFetchSyncFlags:(NSUInteger)variableFetchSyncFlags
{
    _variableFetchSyncFlags = variableFetchSyncFlags;
}

- (BOOL)waitForCompilationCompletion
{
    return _waitForCompilationCompletion;
}

- (void)setWaitForCompilationCompletion:(BOOL)waitForCompilationCompletion
{
    _waitForCompilationCompletion = waitForCompilationCompletion;
}

- (MPSGraphExecutableCompletionHandler)completionHandler
{
    @synchronized(self) {
        return [[_completionHandler copy] autorelease];
    }
}

- (void)setCompletionHandler:(MPSGraphExecutableCompletionHandler)completionHandler
{
    @synchronized(self) {
        if (_completionHandler != completionHandler) {
            [_completionHandler release];
            _completionHandler = [completionHandler copy];
        }
    }
}

- (MPSGraphExecutableScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        return [[_scheduledHandler copy] autorelease];
    }
}

- (void)setScheduledHandler:(MPSGraphExecutableScheduledHandler)scheduledHandler
{
    @synchronized(self) {
        if (_scheduledHandler != scheduledHandler) {
            [_scheduledHandler release];
            _scheduledHandler = [scheduledHandler copy];
        }
    }
}

- (BOOL)preferSynchronousExecution
{
    return _preferSynchronousExecution;
}

- (void)setPreferSynchronousExecution:(BOOL)preferSynchronousExecution
{
    _preferSynchronousExecution = preferSynchronousExecution;
}

- (id)copyWithZone:(NSZone *)zone
{
    MPSGraphExecutableDescriptor *copy = [[[self class] allocWithZone:zone] init];
    if (copy != nil) {
        @synchronized(self) {
            copy->_compilerOptions = _compilerOptions;
            copy->_compilationDescriptor = [_compilationDescriptor copy];
            copy->_variableFetchSyncFlags = _variableFetchSyncFlags;
            copy->_waitForCompilationCompletion = _waitForCompilationCompletion;
            copy->_completionHandler = [_completionHandler copy];
            copy->_scheduledHandler = [_scheduledHandler copy];
            copy->_preferSynchronousExecution = _preferSynchronousExecution;
        }
    }
    return copy;
}

@end

@implementation MPSGraphExecutableSerializationDescriptor

- (instancetype)init
{
    self = [super init];
    if (self != nil) {
        _append = NO;
        _deploymentPlatform = MPSGraphDeploymentPlatformMacOS;
        _minimumDeploymentTarget = nil;
    }
    return self;
}

- (void)dealloc
{
    [_minimumDeploymentTarget release];
    [super dealloc];
}

- (BOOL)append
{
    @synchronized(self) {
        return _append;
    }
}

- (void)setAppend:(BOOL)append
{
    @synchronized(self) {
        _append = append;
    }
}

- (MPSGraphDeploymentPlatform)deploymentPlatform
{
    @synchronized(self) {
        return _deploymentPlatform;
    }
}

- (void)setDeploymentPlatform:(MPSGraphDeploymentPlatform)deploymentPlatform
{
    @synchronized(self) {
        _deploymentPlatform = deploymentPlatform;
    }
}

- (NSString *)minimumDeploymentTarget
{
    @synchronized(self) {
        return [[_minimumDeploymentTarget copy] autorelease];
    }
}

- (void)setMinimumDeploymentTarget:(NSString *)minimumDeploymentTarget
{
    @synchronized(self) {
        if (_minimumDeploymentTarget != minimumDeploymentTarget) {
            [_minimumDeploymentTarget release];
            _minimumDeploymentTarget = [minimumDeploymentTarget copy];
        }
    }
}

@end

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

/*
 This file is part of Darling.

 Copyright (C) 2019 Lubos Dolezel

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

#import <Vision/VNRequest.h>
#import <darling-stub-forwarding.h>

// Value printed on macOS 26.7.3. Test: tests/src/single_app_constants.m
VNComputeStage const VNComputeStageMain = @"VNComputeStageMain";

@implementation VNRequest

@synthesize completionHandler = _completionHandler;
@synthesize preferBackgroundProcessing = _preferBackgroundProcessing;
@synthesize revision = _revision;
@synthesize usesCPUOnly = _usesCPUOnly;

// GUESS: the abstract class has no algorithm, so it reports revision 0 and supports none.
+ (NSUInteger)currentRevision
{
    return 0;
}

+ (NSUInteger)defaultRevision
{
    return [self currentRevision];
}

+ (NSIndexSet *)supportedRevisions
{
    return [NSIndexSet indexSet];
}

- (instancetype)init
{
    return [self initWithCompletionHandler: nil];
}

- (instancetype)initWithCompletionHandler:(VNRequestCompletionHandler)completionHandler
{
    if ((self = [super init])) {
        _completionHandler = [completionHandler copy];
        _revision = [[self class] defaultRevision];
    }
    return self;
}

- (void)dealloc
{
    [_completionHandler release];
    [super dealloc];
}

- (id)copyWithZone:(NSZone *)zone
{
    VNRequest *copy = [[[self class] allocWithZone: zone] initWithCompletionHandler: _completionHandler];
    if (copy) {
        copy->_revision = _revision;
        copy->_preferBackgroundProcessing = _preferBackgroundProcessing;
        copy->_usesCPUOnly = _usesCPUOnly;
    }
    return copy;
}

// Every request fails, so there are never results or work to cancel.
- (NSArray<__kindof VNObservation *> *)results
{
    return nil;
}

- (void)cancel
{
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

/*
This file is part of Darling.

Copyright (C) 2017 Lubos Dolezel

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

#import <PlugInKit/PlugInKit.h>
#import <darling-stub-forwarding.h>
#include <Block.h>
#include <dispatch/dispatch.h>

@implementation PKDiscoveryDriver

- (instancetype)initWithAttributes:(NSDictionary *)attributes
                             flags:(NSUInteger)flags
                             found:(PKDiscoveryDriverFoundBlock)found
{
    self = [super init];
    if (self != nil) {
        if ([attributes isKindOfClass:[NSDictionary class]]) {
            _attributes = [attributes copy];
        }
        _flags = flags;
        if (found != NULL) {
            _found = Block_copy(found);
        }
        _started = NO;
        _cancelled = NO;
    }
    return self;
}

- (void)dealloc
{
    [_attributes release];
    _attributes = nil;
    if (_found != NULL) {
        Block_release(_found);
        _found = NULL;
    }
    [super dealloc];
}

- (void)start
{
    BOOL shouldDispatch = NO;
    @synchronized (self) {
        if (!_started && !_cancelled && _found != NULL) {
            _started = YES;
            shouldDispatch = YES;
        }
    }
    if (!shouldDispatch) {
        return;
    }

    dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
        @autoreleasepool {
            PKDiscoveryDriverFoundBlock callback = NULL;
            @synchronized (self) {
                if (!_cancelled && _found != NULL) {
                    callback = Block_copy(_found);
                }
            }
            if (callback != NULL) {
                callback([NSArray array], nil);
                Block_release(callback);
            }
        }
    });
}

- (void)cancel
{
    PKDiscoveryDriverFoundBlock staleHandler = NULL;
    @synchronized (self) {
        _cancelled = YES;
        staleHandler = _found;
        _found = NULL;
    }
    if (staleHandler != NULL) {
        Block_release(staleHandler);
    }
}

- (BOOL)isCancelled
{
    BOOL cancelled = NO;
    @synchronized (self) {
        cancelled = _cancelled;
    }
    return cancelled;
}

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector {
    return [super methodSignatureForSelector: aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation {
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

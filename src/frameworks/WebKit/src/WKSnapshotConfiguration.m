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

#import <WebKit/WKSnapshotConfiguration.h>
#import "WKStubForwarding.h"

// 64-bit only, like on macOS; the 32-bit slice keeps the stub.
// Test: tests/src/webkit_capture_configurations.m
#if __LP64__

@implementation WKSnapshotConfiguration

- (instancetype)init {
    if ((self = [super init])) {
        _rect = CGRectNull;
        _afterScreenUpdates = YES;
    }
    return self;
}

- (id)copyWithZone:(NSZone *)zone {
    WKSnapshotConfiguration *copy = [[[self class] allocWithZone:zone] init];
    copy.rect = _rect;
    copy.snapshotWidth = _snapshotWidth;
    copy.afterScreenUpdates = _afterScreenUpdates;
    return copy;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation WKSnapshotConfiguration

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

#endif

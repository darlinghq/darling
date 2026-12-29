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

#import <WebKit/WKNavigationAction.h>
#import <WebKit/WKFrameInfo.h>
#if __has_feature(objc_arc)

@implementation WKNavigationAction

- (instancetype)_initWithRequest:(NSURLRequest *)request sourceFrame:(WKFrameInfo *)sourceFrame
    targetFrame:(WKFrameInfo *)targetFrame navigationType:(WKNavigationType)navigationType {
    if ((self = [super init])) {
        _request = [request copy];
        _sourceFrame = [sourceFrame copy];
        _targetFrame = [targetFrame copy];
        _navigationType = navigationType;
    }
    return self;
}

@end

#else
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#import <darling-stub-forwarding.h>

@implementation WKNavigationAction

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

/*
 This file is part of Darling.

 Copyright (C) 2026 Darling Developers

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

#import <UserActivity/UAUserActivityProxy.h>
#import <darling-stub-forwarding.h>
#include <dispatch/dispatch.h>

// Stub class: forwards unknown selectors as nil/0/NO via darling-stub-forwarding.h.
@implementation UAUserActivityProxy

- (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

- (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

+ (NSMethodSignature *)methodSignatureForSelector:(SEL)aSelector
{
    return [super methodSignatureForSelector:aSelector] ?: DarlingStubMethodSignature(aSelector);
}

+ (void)forwardInvocation:(NSInvocation *)anInvocation
{
    DarlingStubForwardInvocation(self, anInvocation);
}

@end

// QUIRK: returns YES and calls completionHandler with (nil, NSCocoaErrorDomain error)
// when unavailable (black-box tier 2, macOS 26 arm64e; async/code unprobed). Test: UserActivity_test.
@implementation NSUserActivity (UAUserActivityMatching)

+ (BOOL)_currentUserActivityProxiesWithOptions:(NSDictionary *)options
                                      matching:(id)matching
                             completionHandler:(void (^)(NSArray *proxies, NSError *error))completionHandler
{
    (void)options;
    (void)matching;
    if (completionHandler != nil) {
        void (^handlerCopy)(NSArray *proxies, NSError *error) = [completionHandler copy];
        if (handlerCopy != nil) {
            dispatch_async(dispatch_get_global_queue(DISPATCH_QUEUE_PRIORITY_DEFAULT, 0), ^{
                @autoreleasepool {
                    NSError *error = [NSError errorWithDomain:NSCocoaErrorDomain
                                                         code:NSFeatureUnsupportedError
                                                     userInfo:nil];
                    handlerCopy(nil, error);
                }
            });
            [handlerCopy release];
        }
    }
    return YES;
}

@end

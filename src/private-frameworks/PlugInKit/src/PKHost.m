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

@implementation PKHost

// GUESS: the default host is a process-wide shared instance; continuous discovery methods are
// implemented below, while unimplemented selectors fall into stub forwarding.
+ (instancetype)defaultHost {
    static PKHost *host;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        host = [[self alloc] init];
    });
    return host;
}

- (id)continuouslyDiscoverPlugInsForAttributes:(NSDictionary *)attributes
                                         flags:(NSUInteger)flags
                                         found:(void (^)(NSArray *plugIns, NSError *error))found
{
    PKDiscoveryDriver *driver = [[[PKDiscoveryDriver alloc] initWithAttributes:attributes
                                                                           flags:flags
                                                                           found:found] autorelease];
    [driver start];
    return driver;
}

- (void)cancelPlugInDiscovery:(id)token
{
    if (![token isKindOfClass:[PKDiscoveryDriver class]]) {
        return;
    }
    [(PKDiscoveryDriver *)token cancel];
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

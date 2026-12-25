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

#import <WebKit/WKUserScript.h>
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKUserScript {
    NSString *_source;
    WKUserScriptInjectionTime _injectionTime;
    BOOL _forMainFrameOnly;
}

@synthesize source = _source;
@synthesize injectionTime = _injectionTime;
@synthesize forMainFrameOnly = _forMainFrameOnly;

- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)injectionTime forMainFrameOnly:(BOOL)forMainFrameOnly {
    if ((self = [super init])) {
        _source = [source copy];
        _injectionTime = injectionTime;
        _forMainFrameOnly = forMainFrameOnly;
    }
    return self;
}

// The script is immutable, so a copy is the script itself.
- (id)copyWithZone:(NSZone *)zone {
    return self;
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kSource, kInjectionTime, kMainFrameOnly;

@implementation WKUserScript

- (instancetype)initWithSource:(NSString *)source injectionTime:(WKUserScriptInjectionTime)injectionTime forMainFrameOnly:(BOOL)forMainFrameOnly {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &kSource, source, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(self, &kInjectionTime, [NSNumber numberWithInteger:injectionTime], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &kMainFrameOnly, [NSNumber numberWithBool:forMainFrameOnly], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (NSString *)source { return objc_getAssociatedObject(self, &kSource); }
- (WKUserScriptInjectionTime)injectionTime { return (WKUserScriptInjectionTime)[objc_getAssociatedObject(self, &kInjectionTime) integerValue]; }
- (BOOL)isForMainFrameOnly { return [objc_getAssociatedObject(self, &kMainFrameOnly) boolValue]; }

// The script is immutable, so a copy is the script itself.
- (id)copyWithZone:(NSZone *)zone {
    return [self retain];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif

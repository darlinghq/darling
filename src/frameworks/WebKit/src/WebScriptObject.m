/*
 This file is part of Darling.

 Copyright (C) 2025 Darling Developers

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

#import <WebKit/WebScriptObject.h>
#import <Foundation/NSMethodSignature.h>
#import <Foundation/NSInvocation.h>
#import <darling-stub-forwarding.h>
#import "proxy/WKRScript.h"

// A WebScriptObject of the stub stands for a JavaScript object of the WebKit runner (proxy/WKRScript).
// Its methods answer nil when there is none, or when the runner is gone.
@implementation WebScriptObject

- (id)_initWithScriptState:(WebScriptObjectPrivate *)state
{
    self = [super init];
    if (self != nil) {
        _private = [state retain];
    }
    return self;
}

- (WebScriptObjectPrivate *)_scriptState
{
    return _private;
}

- (void)dealloc
{
    if (_private != nil) {
        WKRScriptProxyWasReleased(self, _private);
        [_private release];
    }
    [super dealloc];
}

+ (BOOL)throwException:(NSString *)exceptionMessage
{
    return WKRScriptSetException(exceptionMessage);
}

- (void)setException:(NSString *)description
{
    WKRScriptSetException(description);
}

- (id)callWebScriptMethod:(NSString *)name withArguments:(NSArray *)arguments
{
    return WKRScriptRequest(self, WKR_SCRIPT_CALL_METHOD, name, 0, arguments);
}

- (id)evaluateWebScript:(NSString *)script
{
    return WKRScriptRequest(self, WKR_SCRIPT_EVAL, script, 0, nil);
}

- (void)removeWebScriptKey:(NSString *)name
{
    WKRScriptRequest(self, WKR_SCRIPT_REMOVE_KEY, name, 0, nil);
}

- (NSString *)stringRepresentation
{
    id result = WKRScriptRequest(self, WKR_SCRIPT_DESCRIBE, nil, 0, nil);
    return [result isKindOfClass:[NSString class]] ? result : nil;
}

- (id)webScriptValueAtIndex:(unsigned)index
{
    return WKRScriptRequest(self, WKR_SCRIPT_GET_INDEX, nil, index, nil);
}

- (void)setWebScriptValueAtIndex:(unsigned)index value:(id)value
{
    WKRScriptRequest(self, WKR_SCRIPT_SET_INDEX, nil, index, [NSArray arrayWithObjects:value, nil]);
}

- (id)valueForKey:(NSString *)key
{
    id result;
    if (_private == nil) {
        return [super valueForKey:key];
    }
    result = WKRScriptRequest(self, WKR_SCRIPT_GET_KEY, key, 0, nil);
    // an undefined property is looked up in the object, as WebKit does
    return result == [WebUndefined undefined] ? [super valueForKey:key] : result;
}

- (void)setValue:(id)value forKey:(NSString *)key
{
    if (_private == nil) {
        [super setValue:value forKey:key];
        return;
    }
    WKRScriptRequest(self, WKR_SCRIPT_SET_KEY, key, 0, [NSArray arrayWithObjects:value, nil]);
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

// WebUndefined is the one-instance object that stands for a JavaScript undefined value.
@implementation WebUndefined

+ (WebUndefined *)undefined
{
    static WebUndefined *undefined;
    // no dispatch_once: the ppc slice is built without blocks
    @synchronized (self) {
        if (undefined == nil) {
            undefined = [[super allocWithZone:NULL] init];
        }
    }
    return undefined;
}

+ (id)allocWithZone:(NSZone *)zone
{
    return [self undefined];
}

- (id)copyWithZone:(NSZone *)zone
{
    return self;
}

- (id)retain
{
    return self;
}

- (oneway void)release
{
}

- (id)autorelease
{
    return self;
}

- (NSUInteger)retainCount
{
    return NSUIntegerMax;
}

- (void)encodeWithCoder:(NSCoder *)coder
{
}

- (id)initWithCoder:(NSCoder *)coder
{
    return [WebUndefined undefined];
}

- (NSString *)description
{
    return @"undefined";
}

@end

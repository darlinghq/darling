/*
 This file is part of Darling.

 Copyright (C) 2026 Lubos Dolezel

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

// The methods of DOM objects for the client (WKR_SCRIPT_DOM_INVOKE): the method of the same name is
// invoked on the real DOM object, and what a script value has no form for is packed in a
// dictionary (WKRValue.h). ARC.

#import "WKRRunnerDOM.h"
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include "WKRValue.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

// The methods of the view for its selection.
static BOOL isSelectionMethod(NSString *name)
{
    static NSSet *names;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        names = [NSSet setWithObjects:@"selectedDOMRange", @"selectionAffinity", @"setSelectedDOMRange:affinity:",
            @"computedStyleForElement:pseudoElement:", @"styleDeclarationWithText:", @"typingStyle", @"setTypingStyle:",
            @"applyStyle:", @"replaceSelectionWithNode:", @"replaceSelectionWithText:",
            @"replaceSelectionWithMarkupString:", @"deleteSelection", nil];
    });
    return [names containsObject:name];
}

// Only methods the DOM classes themselves define, and none that manages memory.
static BOOL isDOMMethod(id target, SEL selector)
{
    Class base = [DOMObject class];
    if (![target isKindOfClass:base] || selector == NSSelectorFromString(@"dealloc")) {
        return NO;
    }
    for (Class c = object_getClass(target); c != Nil && c != class_getSuperclass(base); c = class_getSuperclass(c)) {
        unsigned count = 0;
        Method *methods = class_copyMethodList(c, &count);
        BOOL found = NO;
        for (unsigned i = 0; i < count && !found; i++) {
            found = method_getName(methods[i]) == selector;
        }
        free(methods);
        if (found) {
            return YES;
        }
    }
    return NO;
}

static NSArray *packedRect(NSRect r)
{
    return @[ @(r.origin.x), @(r.origin.y), @(r.size.width), @(r.size.height) ];
}

static NSDictionary *packedData(NSString *key, NSData *data)
{
    return data ? @{ key : [[NSString alloc] initWithData:data encoding:NSISOLatin1StringEncoding] } : nil;
}

static id packedObject(WKRHostedView *view, id value)
{
    if ([value isKindOfClass:[NSURL class]]) {
        return @{ WKR_DOM_URL : [value absoluteString] };
    }
    if ([value isKindOfClass:[NSColor class]]) {
        NSColor *color = [value colorUsingColorSpaceName:NSCalibratedRGBColorSpace];
        return color ? @{ WKR_DOM_COLOR : @[ @(color.redComponent), @(color.greenComponent), @(color.blueComponent),
                                             @(color.alphaComponent) ] } : nil;
    }
    if ([value isKindOfClass:[NSImage class]]) {
        return packedData(WKR_DOM_IMAGE, [value TIFFRepresentation]);
    }
    if ([value isKindOfClass:[WebArchive class]]) {
        return packedData(WKR_DOM_ARCHIVE, [value data]);
    }
    if ([value isKindOfClass:[WebFrame class]]) {
        return @{ WKR_DOM_FRAME : [view packedFrame:value] };
    }
    if ([value isKindOfClass:[NSArray class]]) {    // of rectangles, lineBoxRects
        NSMutableArray *rects = [NSMutableArray array];
        for (id element in value) {
            if ([element isKindOfClass:[NSValue class]] && strcmp([element objCType], @encode(NSRect)) == 0) {
                [rects addObject:packedRect([element rectValue])];
            }
        }
        return @{ WKR_DOM_RECTS : rects };
    }
    return value;
}

// NO for a type no DOM method has.
static BOOL setArgument(NSInvocation *invocation, NSUInteger index, const char *type, id value, NSMutableArray *kept)
{
    NSNumber *number = [value isKindOfClass:[NSNumber class]] ? value : nil;
    switch (*type) {
    case '@': {
        __unsafe_unretained id object = nil;
        if ([value isKindOfClass:[NSDictionary class]]) {
            NSString *URL = value[WKR_DOM_URL];
            value = URL ? [NSURL URLWithString:URL] : nil;
        }
        if (value != nil && value != [NSNull null]) {
            [kept addObject:value];
            object = value;
        }
        [invocation setArgument:&object atIndex:index];
        return YES;
    }
#define NUMBER(code, ctype, conversion) \
    case code: { ctype v = (ctype)number.conversion; [invocation setArgument:&v atIndex:index]; return YES; }
    NUMBER('c', char, intValue)
    NUMBER('C', unsigned char, intValue)
    NUMBER('B', _Bool, boolValue)
    NUMBER('s', short, intValue)
    NUMBER('S', unsigned short, intValue)
    NUMBER('i', int, longLongValue)
    NUMBER('I', unsigned, longLongValue)
    NUMBER('l', long, longLongValue)
    NUMBER('L', unsigned long, longLongValue)
    NUMBER('q', long long, longLongValue)
    NUMBER('Q', unsigned long long, longLongValue)
    NUMBER('f', float, floatValue)
    NUMBER('d', double, doubleValue)
#undef NUMBER
    }
    return NO;
}

static id resultOf(WKRHostedView *view, NSInvocation *invocation, const char *type)
{
    switch (*type) {
    case '@': {
        __unsafe_unretained id object = nil;
        [invocation getReturnValue:&object];
        return packedObject(view, object);
    }
#define NUMBER(code, ctype) \
    case code: { ctype v = 0; [invocation getReturnValue:&v]; return @((double)v); }
    NUMBER('c', char)
    NUMBER('C', unsigned char)
    NUMBER('B', _Bool)
    NUMBER('s', short)
    NUMBER('S', unsigned short)
    NUMBER('i', int)
    NUMBER('I', unsigned)
    NUMBER('l', long)
    NUMBER('L', unsigned long)
    NUMBER('q', long long)
    NUMBER('Q', unsigned long long)
    NUMBER('f', float)
    NUMBER('d', double)
#undef NUMBER
    case '{':
        if (strcmp(type, @encode(NSRect)) == 0) {
            NSRect rect = NSZeroRect;
            [invocation getReturnValue:&rect];
            return packedRect(rect);
        }
        break;
    }
    return nil;
}

id WKRRunnerInvokeDOM(WKRHostedView *view, id target, NSString *name, NSArray *arguments)
{
    SEL selector = NSSelectorFromString(name);
    if (target == view.webView ? !isSelectionMethod(name) : !isDOMMethod(target, selector)) {
        return [WebUndefined undefined];
    }
    NSMethodSignature *signature = [target methodSignatureForSelector:selector];
    if (signature == nil || signature.numberOfArguments != arguments.count + 2) {
        return [WebUndefined undefined];
    }
    NSInvocation *invocation = [NSInvocation invocationWithMethodSignature:signature];
    NSMutableArray *kept = [NSMutableArray array];
    invocation.target = target;
    invocation.selector = selector;
    for (NSUInteger i = 0; i < arguments.count; i++) {
        if (!setArgument(invocation, i + 2, [signature getArgumentTypeAtIndex:i + 2], arguments[i], kept)) {
            return [WebUndefined undefined];
        }
    }
    @try {
        [invocation invoke];
    } @catch (NSException *e) {
        NSMutableDictionary *raised = [NSMutableDictionary dictionaryWithObject:e.name forKey:WKR_DOM_EXCEPTION];
        raised[WKR_DOM_REASON] = e.reason;
        raised[WKR_DOM_CODE] = e.userInfo[e.name];
        return raised;
    }
    return resultOf(view, invocation, signature.methodReturnType);
}

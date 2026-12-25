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

#import "WKRScript.h"
#import "WKRClient.h"
#import "WKRDOM.h"
#import "WKRRemoteView.h"
#import <AppKit/AppKit.h>
#import <WebKit/DOM.h>
#import "../WebViewInternal.h"
#import <objc/runtime.h>
#import <objc/message.h>
#include "WKRLegacyWire.h"
#include "WKRValue.h"
#include <stdlib.h>
#include <string.h>

#define WKR_SCRIPT_TIMEOUT_MS 10000u
// The most arguments of an exported method: the runner has one trampoline per count.
#define WKR_SCRIPT_MAX_ARGUMENTS 10u

@interface WKRRemoteView (WKRScript)
- (uint32_t)_ensureRemoteView;
@end

@interface WebViewPrivate (WKRScriptFrames)
- (WebFrame *)_frameForRef:(const WKRFrameRef *)ref;
- (WebFrame *)_readFrame:(WKRReader *)r;
@end

// The WebScripting informal protocol (WebScriptObject.h of macOS), as far as it is asked here.
@interface NSObject (WKRWebScripting)
+ (NSString *)webScriptNameForSelector:(SEL)selector;
+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector;
+ (NSString *)webScriptNameForKey:(const char *)name;
+ (BOOL)isKeyExcludedFromWebScript:(const char *)name;
- (id)invokeUndefinedMethodFromWebScript:(NSString *)name withArguments:(NSArray *)arguments;
- (id)invokeDefaultMethodWithArguments:(NSArray *)arguments;
- (void)finalizeForWebScript;
- (NSArray *)attributeKeys;
@end

@implementation WebScriptObjectPrivate
@end

@interface WebScriptObject (WKRScriptState)
- (id)_initWithScriptState:(WebScriptObjectPrivate *)state;
- (WebScriptObjectPrivate *)_scriptState;
@end

// An object of the client that scripts of a view hold.
@interface WKRExport : NSObject {
@public
    id object;
    uint32_t handle;
    uint32_t references;           // sent to the runner and not given back
    NSMutableDictionary *methods;  // method name (collectMethods) -> NSString of the selector
}
@end

@implementation WKRExport
- (void)dealloc
{
    [object release];
    [methods release];
    [super dealloc];
}
@end

// Per view: the proxies of runner objects (not retained) and the exported client objects.
@interface WKRScriptView : NSObject {
@public
    NSMutableDictionary *proxies;   // NSNumber handle -> NSValue of a WebScriptObject, not retained
    NSMutableDictionary *exports;   // NSNumber handle -> WKRExport
    NSMutableDictionary *handles;   // NSValue of a client object -> NSNumber handle
    uint32_t nextHandle;
    WebScriptObject *window;        // handle 0, retained
}
@end

@implementation WKRScriptView
- (id)init
{
    self = [super init];
    if (self != nil) {
        proxies = [[NSMutableDictionary alloc] init];
        exports = [[NSMutableDictionary alloc] init];
        handles = [[NSMutableDictionary alloc] init];
    }
    return self;
}

- (void)dealloc
{
    [window release];
    [proxies release];
    [exports release];
    [handles release];
    [super dealloc];
}
@end

static NSMutableDictionary *gScriptViews;   // NSNumber view ID -> WKRScriptView
static NSString *gException;                // of the client method being called, retained

static NSNumber *numberKey(uint32_t value)
{
    return [NSNumber numberWithUnsignedInt:value];
}

static WKRScriptView *scriptView(uint32_t viewID, BOOL create)
{
    WKRScriptView *state = [gScriptViews objectForKey:numberKey(viewID)];
    if (state == nil && create && viewID != 0) {
        if (gScriptViews == nil) {
            gScriptViews = [[NSMutableDictionary alloc] init];
        }
        state = [[WKRScriptView alloc] init];
        [gScriptViews setObject:state forKey:numberKey(viewID)];
        [state release];
    }
    return state;
}

void WKRScriptViewWasRemoved(uint32_t viewID)
{
    [gScriptViews removeObjectForKey:numberKey(viewID)];
}

BOOL WKRScriptSetException(NSString *description)
{
    NSString *copy = [description copy];
    [gException release];
    gException = copy;
    return YES;
}

static NSString *stringFromBytes(const uint8_t *bytes, uint32_t length)
{
    NSString *string = [[NSString alloc] initWithBytes:(bytes ? (const void *)bytes : "") length:length encoding:NSUTF8StringEncoding];
    return [string autorelease];
}

static NSString *stringFromReader(WKRReader *r)
{
    uint32_t length = 0;
    int isNull = 0;
    const uint8_t *bytes = WKRReadBytes(r, &length, &isNull);
    return (r->failed || isNull) ? nil : stringFromBytes(bytes, length);
}

static void writeString(WKRWriter *w, NSString *string)
{
    NSData *data = string ? [string dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES] : nil;
    if (data == nil) {
        WKRWriteNullBytes(w);
    } else {
        WKRWriteBytes(w, [data length] ? [data bytes] : "", (uint32_t)[data length]);
    }
}

#pragma mark - Describing the client's objects

// id or a scalar, the types WebScripting can export (void only as a result).
static char scriptType(const char *type)
{
    while (*type != 0 && strchr("rnNoORV", *type) != NULL) {
        type++;
    }
    return (*type != 0 && strchr("@cCsSiIlLqQfdBv", *type) != NULL) ? *type : 0;
}

static BOOL methodIsExportable(Method method)
{
    unsigned i, count = method_getNumberOfArguments(method);
    char type[128];
    if (count < 2 || count - 2 > WKR_SCRIPT_MAX_ARGUMENTS) {
        return NO;
    }
    method_getReturnType(method, type, sizeof(type));
    if (scriptType(type) == 0) {
        return NO;
    }
    for (i = 2; i < count; i++) {
        method_getArgumentType(method, i, type, sizeof(type));
        if (scriptType(type) == 0 || scriptType(type) == 'v') {
            return NO;
        }
    }
    return YES;
}

static BOOL overridesNSObject(id object, SEL selector)
{
    Method method = class_getInstanceMethod(object_getClass(object), selector);
    Method base = class_getInstanceMethod([NSObject class], selector);
    return method != NULL && (base == NULL || method_getImplementation(method) != method_getImplementation(base));
}

// Exported methods: the names the runner's stand-in gives WebKit for them -> selector name, and their argument
// counts. WebKit's bridge finds a method for a script name by converting the name to selector form ('_' becomes
// ':', "$_" '_' and "$$" '$') and comparing that with the selector name and with the name the class's
// +webScriptNameForSelector: gives. So each method is listed under the latter, if any, and under its selector name,
// and the stand-in gives WebKit those names unchanged: script reaches the method by the same names as it would the
// object itself. As documented, nothing is exported unless the class implements the exclusion method and answers
// NO. Black-box observation on macOS 10.14.4 and 26.7.3 (x86_64, legacy WebView, an object set on the window script
// object) agrees: a class without isSelectorExcludedFromWebScript: / isKeyExcludedFromWebScript: exposes neither
// methods nor keys, one answering NO exposes its own methods and instance variables, and NSObject's methods are
// never exposed. The two methods are independent: a class with only one of them exposes that kind of name alone. Guest test: tests/webkit-runner/proxy (proxy-legacy script).
static void addMethodName(NSString *name, Method method, NSMutableDictionary *methods, NSMutableArray *names,
                          NSMutableArray *counts)
{
    if (name == nil || [methods objectForKey:name] != nil) {
        return;    // overridden by a subclass, or a clash of names
    }
    [methods setObject:NSStringFromSelector(method_getName(method)) forKey:name];
    [names addObject:name];
    [counts addObject:numberKey(method_getNumberOfArguments(method) - 2)];
}

static void collectMethods(id object, NSMutableDictionary *methods, NSMutableArray *names, NSMutableArray *counts)
{
    Class objectClass = [object class];
    Class c;
    if (![objectClass respondsToSelector:@selector(isSelectorExcludedFromWebScript:)]) {
        return;
    }
    for (c = object_getClass(object); c != Nil && c != [NSObject class]; c = class_getSuperclass(c)) {
        unsigned i, count = 0;
        Method *list = class_copyMethodList(c, &count);
        for (i = 0; i < count; i++) {
            SEL selector = method_getName(list[i]);
            if (!methodIsExportable(list[i]) || [objectClass isSelectorExcludedFromWebScript:selector]) {
                continue;
            }
            if ([objectClass respondsToSelector:@selector(webScriptNameForSelector:)]) {
                addMethodName([objectClass webScriptNameForSelector:selector], list[i], methods, names, counts);
            }
            addMethodName(NSStringFromSelector(selector), list[i], methods, names, counts);
        }
        free(list);
    }
}

// Exported properties: the script names are what the runner's stand-in asks for, and map to keys.
static void addKey(Class objectClass, const char *key, NSMutableDictionary *keys)
{
    NSString *name = nil;
    if ([objectClass isKeyExcludedFromWebScript:key]) {
        return;
    }
    if ([objectClass respondsToSelector:@selector(webScriptNameForKey:)]) {
        name = [objectClass webScriptNameForKey:key];
    }
    if (name == nil) {
        name = [NSString stringWithUTF8String:key];
    }
    [keys setObject:[NSString stringWithUTF8String:key] forKey:name];
}

static void collectKeys(id object, NSMutableDictionary *keys)
{
    Class objectClass = [object class];
    NSArray *attributes = nil;
    Class c;
    if (![objectClass respondsToSelector:@selector(isKeyExcludedFromWebScript:)]) {
        return;
    }
    if ([object respondsToSelector:@selector(attributeKeys)]) {
        attributes = [object attributeKeys];
    }
    if ([attributes count] > 0) {
        NSUInteger i;
        for (i = 0; i < [attributes count]; i++) {
            addKey(objectClass, [[attributes objectAtIndex:i] UTF8String], keys);
        }
        return;
    }
    for (c = object_getClass(object); c != Nil && c != [NSObject class]; c = class_getSuperclass(c)) {
        unsigned i, count = 0;
        Ivar *list = class_copyIvarList(c, &count);
        for (i = 0; i < count; i++) {
            const char *name = ivar_getName(list[i]);
            const char *type = ivar_getTypeEncoding(list[i]);
            if (name != NULL && type != NULL && scriptType(type) != 0 && strcmp(name, "isa") != 0) {
                addKey(objectClass, name, keys);
            }
        }
        free(list);
    }
}

// Keys are kept in the methods dictionary too, under a ':' prefix (a selector name does not start with ':' in
// practice).
static NSString *keyEntry(NSString *scriptName)
{
    return [@":" stringByAppendingString:scriptName];
}

static void writeClientObject(WKRWriter *w, WKRScriptView *state, id object)
{
    NSValue *pointer = [NSValue valueWithNonretainedObject:object];
    NSNumber *existing = [state->handles objectForKey:pointer];
    WKRExport *entry = existing ? [state->exports objectForKey:existing] : nil;
    NSMutableDictionary *methods = [NSMutableDictionary dictionary];
    NSMutableDictionary *keys = [NSMutableDictionary dictionary];
    NSMutableArray *names = [NSMutableArray array];
    NSMutableArray *counts = [NSMutableArray array];
    NSArray *keyNames;
    NSUInteger i;
    uint32_t flags = 0;

    collectMethods(object, methods, names, counts);
    collectKeys(object, keys);
    keyNames = [keys allKeys];
    if ([object respondsToSelector:@selector(invokeUndefinedMethodFromWebScript:withArguments:)]) {
        flags |= WKR_OBJECT_UNDEFINED_METHOD;
    }
    if ([object respondsToSelector:@selector(invokeDefaultMethodWithArguments:)]) {
        flags |= WKR_OBJECT_DEFAULT_METHOD;
    }
    if (overridesNSObject(object, @selector(valueForUndefinedKey:)) || overridesNSObject(object, @selector(setValue:forUndefinedKey:))) {
        flags |= WKR_OBJECT_UNDEFINED_KEY;
    }
    if (entry == nil) {
        entry = [[[WKRExport alloc] init] autorelease];
        entry->object = [object retain];
        entry->handle = ++state->nextHandle;
        entry->methods = [[NSMutableDictionary alloc] init];
        [state->exports setObject:entry forKey:numberKey(entry->handle)];
        [state->handles setObject:numberKey(entry->handle) forKey:pointer];
    }
    entry->references++;
    [entry->methods addEntriesFromDictionary:methods];
    for (i = 0; i < [keyNames count]; i++) {
        NSString *name = [keyNames objectAtIndex:i];
        [entry->methods setObject:[keys objectForKey:name] forKey:keyEntry(name)];
    }

    WKRValueWriteObject(w, entry->handle, object_getClassName(object), flags, (uint32_t)[names count]);
    for (i = 0; i < [names count]; i++) {
        writeString(w, [names objectAtIndex:i]);
        WKRWriteU32(w, [[counts objectAtIndex:i] unsignedIntValue]);
    }
    WKRWriteU32(w, (uint32_t)[keyNames count]);
    for (i = 0; i < [keyNames count]; i++) {
        writeString(w, [keyNames objectAtIndex:i]);
    }
}

#pragma mark - Values

static void writeValue(WKRWriter *w, WKRScriptView *state, uint32_t viewID, id value, unsigned depth)
{
    if (value == nil || value == [WebUndefined undefined] || depth >= WKR_VALUE_MAX_DEPTH) {
        WKRValueWriteUndefined(w);
    } else if (value == [NSNull null]) {
        WKRValueWriteNull(w);
    } else if (value == (id)kCFBooleanTrue || value == (id)kCFBooleanFalse) {
        WKRValueWriteBool(w, value == (id)kCFBooleanTrue);
    } else if ([value isKindOfClass:[NSNumber class]]) {
        WKRValueWriteNumber(w, [value doubleValue]);
    } else if ([value isKindOfClass:[NSString class]]) {
        NSData *data = [value dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
        WKRValueWriteString(w, [data bytes], (uint32_t)[data length]);
    } else if ([value isKindOfClass:[NSDate class]]) {
        WKRValueWriteDate(w, [value timeIntervalSinceReferenceDate]);
    } else if ([value isKindOfClass:[NSArray class]]) {
        NSUInteger i, count = [value count];
        WKRValueWriteArray(w, (uint32_t)count);
        for (i = 0; i < count; i++) {
            writeValue(w, state, viewID, [value objectAtIndex:i], depth + 1);
        }
    } else if ([value isKindOfClass:[NSDictionary class]]) {
        NSMutableArray *keys = [NSMutableArray array];
        NSEnumerator *enumerator = [value keyEnumerator];
        NSUInteger i;
        id key;
        while ((key = [enumerator nextObject]) != nil) {
            if ([key isKindOfClass:[NSString class]]) {
                [keys addObject:key];
            }
        }
        WKRValueWriteDictionary(w, (uint32_t)[keys count]);
        for (i = 0; i < [keys count]; i++) {
            writeString(w, [keys objectAtIndex:i]);
            writeValue(w, state, viewID, [value objectForKey:[keys objectAtIndex:i]], depth + 1);
        }
    } else if ([value isKindOfClass:[WebScriptObject class]]) {
        WebScriptObjectPrivate *proxy = [value _scriptState];
        if (proxy != nil && proxy->viewID == viewID) {
            WKRValueWriteRef(w, proxy->handle);
        } else {
            WKRValueWriteUndefined(w);    // an object of another page's view
        }
    } else {
        writeClientObject(w, state, value);
    }
}

// The proxy class for the class names of a runner object, nearest first.
static Class proxyClass(NSString *classNames)
{
    NSArray *names = [classNames componentsSeparatedByString:@":"];
    NSUInteger i;
    for (i = 0; i < [names count]; i++) {
        NSString *name = [names objectAtIndex:i];
        Class c;
        c = NSClassFromString(name);
        if (c != Nil && [c isSubclassOfClass:[WebScriptObject class]]) {
            return c;
        }
    }
    return [WebScriptObject class];
}

static WebScriptObject *makeProxy(Class c, uint32_t viewID, uint32_t handle)
{
    WebScriptObjectPrivate *proxyState = [[WebScriptObjectPrivate alloc] init];
    WebScriptObject *proxy;
    proxyState->viewID = viewID;
    proxyState->handle = handle;
    proxy = [[c alloc] _initWithScriptState:proxyState];
    [proxyState release];
    return [proxy autorelease];
}

static WebScriptObject *windowProxy(WKRScriptView *state, uint32_t viewID)
{
    if (state->window == nil) {
        // the view of the page's document, as in WebKit
        state->window = [makeProxy([DOMAbstractView class], viewID, 0) retain];
    }
    return state->window;
}

static id readValue(WKRReader *r, WKRScriptView *state, uint32_t viewID, unsigned depth)
{
    WKRValue item;
    uint32_t i;

    if (!WKRValueRead(r, &item, depth)) {
        return nil;
    }
    switch (item.tag) {
    case WKR_VALUE_UNDEFINED:
        return [WebUndefined undefined];
    case WKR_VALUE_BOOL:
        return [NSNumber numberWithBool:(item.number != 0)];
    case WKR_VALUE_NUMBER:
        return [NSNumber numberWithDouble:item.number];
    case WKR_VALUE_DATE:
        return [NSDate dateWithTimeIntervalSinceReferenceDate:item.number];
    case WKR_VALUE_STRING:
        return stringFromBytes(item.string, item.length);
    case WKR_VALUE_ARRAY: {
        NSMutableArray *array = [NSMutableArray array];
        for (i = 0; i < item.count && !r->failed; i++) {
            id element = readValue(r, state, viewID, depth + 1);
            [array addObject:(element ? element : [NSNull null])];
        }
        return array;
    }
    case WKR_VALUE_DICTIONARY: {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        for (i = 0; i < item.count && !r->failed; i++) {
            NSString *key = stringFromReader(r);
            id element = readValue(r, state, viewID, depth + 1);
            if (key != nil) {
                [dictionary setObject:(element ? element : [NSNull null]) forKey:key];
            }
        }
        return dictionary;
    }
    case WKR_VALUE_OBJECT: {
        // the runner's objects have no exported methods or keys to skip
        NSValue *value;
        WebScriptObject *proxy;
        if (item.count != 0 || WKRReadU32(r) != 0 || r->failed) {
            r->failed = 1;
            return nil;
        }
        value = [state->proxies objectForKey:numberKey(item.handle)];
        proxy = (WebScriptObject *)[value nonretainedObjectValue];
        if (proxy == nil) {
            proxy = makeProxy(proxyClass(stringFromBytes(item.string, item.length)), viewID, item.handle);
            [state->proxies setObject:[NSValue valueWithNonretainedObject:proxy] forKey:numberKey(item.handle)];
        } else {
            [[proxy retain] autorelease];
        }
        [proxy _scriptState]->references++;
        return proxy;
    }
    case WKR_VALUE_REF: {
        WKRExport *entry;
        if (item.handle == 0) {
            return windowProxy(state, viewID);
        }
        entry = [state->exports objectForKey:numberKey(item.handle)];
        return entry ? [[entry->object retain] autorelease] : nil;
    }
    default:
        return nil;    // null
    }
}

#pragma mark - Requests to the runner

id WKRScriptRequest(WebScriptObject *object, uint32_t operation, NSString *name, uint32_t index, NSArray *values)
{
    WebScriptObjectPrivate *target = [object _scriptState];
    WKRScriptView *state;
    WKRChannel *channel;
    WKRWriter w;
    WKRMessage reply;
    uint32_t serial;
    NSUInteger i, count = [values count];
    id result = nil;

    if (target == nil || (state = scriptView(target->viewID, NO)) == nil) {
        return nil;
    }
    channel = WKRClientCurrentChannel();
    if (channel == NULL) {
        return nil;
    }
    [[state retain] autorelease];    // the view may go away while we wait
    serial = WKRChannelBeginMessage(channel, &w, target->viewID, WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, operation);
    WKRWriteU32(&w, target->handle);
    writeString(&w, name);
    WKRWriteU32(&w, index);
    WKRWriteU32(&w, (uint32_t)count);
    for (i = 0; i < count; i++) {
        writeValue(&w, state, target->viewID, [values objectAtIndex:i], 0);
    }
    if (WKRChannelSendSync(channel, WKR_MSG_SCRIPT_CALL, &w, MACH_PORT_NULL, 0, serial, WKR_SCRIPT_TIMEOUT_MS, &reply) != 0) {
        return nil;
    }
    if (WKRReadI32(&reply.body) == WKR_STATUS_OK && !reply.body.failed) {
        result = readValue(&reply.body, state, target->viewID, 0);
    }
    WKRMessageDispose(&reply);
    return result;
}

static void sendRelease(uint32_t viewID, uint32_t handle, uint32_t references)
{
    WKRChannel *channel = WKRClientCurrentChannel();
    WKRWriter w;
    if (channel == NULL || references == 0 || scriptView(viewID, NO) == nil) {
        return;
    }
    WKRChannelBeginMessage(channel, &w, viewID, 0);
    WKRWriteU32(&w, handle);
    WKRWriteU32(&w, references);
    WKRChannelSend(channel, WKR_MSG_SCRIPT_RELEASE, &w, MACH_PORT_NULL, 0);
}

// The last release of a proxy is expected on the main thread, like every use of WebKit.
void WKRScriptProxyWasReleased(WebScriptObject *object, WebScriptObjectPrivate *state)
{
    if (state->handle == 0) {
        return;
    }
    if ([NSThread isMainThread]) {
        WKRScriptView *view = scriptView(state->viewID, NO);
        NSValue *value;
        if (view == nil) {
            return;
        }
        value = [view->proxies objectForKey:numberKey(state->handle)];
        if ([value nonretainedObjectValue] == (void *)object) {
            [view->proxies removeObjectForKey:numberKey(state->handle)];
        }
        sendRelease(state->viewID, state->handle, state->references);
    }
    // Off the main thread the table cannot be touched: the references are kept until the view goes.
}

#pragma mark - Frames

WebFrame *WKRScriptFrame(WebScriptObject *object, NSArray *frame)
{
    WebScriptObjectPrivate *target = [object _scriptState];
    id owner = target ? [WKRClientViewForID(target->viewID) owner] : nil;
    WKRFrameRef ref;
    if (![owner isKindOfClass:[WebViewPrivate class]] || [frame count] != 3) {
        return nil;
    }
    ref.frameID = [[frame objectAtIndex:0] unsignedIntValue];
    ref.parentID = [[frame objectAtIndex:1] unsignedIntValue];
    ref.name = (char *)[[frame objectAtIndex:2] UTF8String];
    return [owner _frameForRef:&ref];
}

#pragma mark - Calls from scripts

static void setArgument(NSInvocation *invocation, NSUInteger index, char type, id value)
{
    id number = (value == [WebUndefined undefined] || value == [NSNull null]) ? nil : value;
    double d = [number respondsToSelector:@selector(doubleValue)] ? [number doubleValue] : 0;
    long long ll = (d == d && d > -9.2e18 && d < 9.2e18) ? (long long)d : 0;
    switch (type) {
    case '@': [invocation setArgument:&value atIndex:index]; break;
    case 'c': case 'C': { char v = (char)ll; [invocation setArgument:&v atIndex:index]; break; }
    case 's': case 'S': { short v = (short)ll; [invocation setArgument:&v atIndex:index]; break; }
    case 'B': { _Bool v = (d != 0); [invocation setArgument:&v atIndex:index]; break; }
    case 'i': case 'I': { int v = (int)ll; [invocation setArgument:&v atIndex:index]; break; }
    case 'l': case 'L': { long v = (long)ll; [invocation setArgument:&v atIndex:index]; break; }
    case 'q': case 'Q': [invocation setArgument:&ll atIndex:index]; break;
    case 'f': { float v = (float)d; [invocation setArgument:&v atIndex:index]; break; }
    case 'd': [invocation setArgument:&d atIndex:index]; break;
    }
}

static id resultOf(NSInvocation *invocation, char type)
{
    union { id o; char c; unsigned char uc; short s; unsigned short us; _Bool b; int i; unsigned ui; long l;
            unsigned long ul; long long q; unsigned long long uq; float f; double d; } v;
    memset(&v, 0, sizeof(v));
    if (type == 'v' || type == 0) {
        return nil;
    }
    [invocation getReturnValue:&v];
    switch (type) {
    case '@': return v.o;
    case 'c': return [NSNumber numberWithInt:v.c];
    case 'C': return [NSNumber numberWithInt:v.uc];
    case 's': return [NSNumber numberWithInt:v.s];
    case 'S': return [NSNumber numberWithInt:v.us];
    case 'B': return [NSNumber numberWithBool:v.b];
    case 'i': return [NSNumber numberWithInt:v.i];
    case 'I': return [NSNumber numberWithUnsignedInt:v.ui];
    case 'l': return [NSNumber numberWithLong:v.l];
    case 'L': return [NSNumber numberWithUnsignedLong:v.ul];
    case 'q': return [NSNumber numberWithLongLong:v.q];
    case 'Q': return [NSNumber numberWithUnsignedLongLong:v.uq];
    case 'f': return [NSNumber numberWithFloat:v.f];
    case 'd': return [NSNumber numberWithDouble:v.d];
    }
    return nil;
}

static id performClientCall(WKRExport *entry, uint32_t operation, NSString *name, NSArray *arguments)
{
    id object = entry->object;
    id first = [arguments count] > 0 ? [arguments objectAtIndex:0] : nil;
    if (first == [NSNull null]) {
        first = nil;
    }
    switch (operation) {
    case WKR_CLIENT_INVOKE: {
        NSString *selectorName = [entry->methods objectForKey:name];
        SEL selector;
        NSMethodSignature *signature;
        NSInvocation *invocation;
        NSUInteger i, count;
        if (selectorName == nil) {
            return nil;
        }
        selector = NSSelectorFromString(selectorName);
        signature = [object methodSignatureForSelector:selector];
        if (signature == nil) {
            return nil;
        }
        invocation = [NSInvocation invocationWithMethodSignature:signature];
        [invocation setTarget:object];
        [invocation setSelector:selector];
        count = [signature numberOfArguments];
        for (i = 2; i < count; i++) {
            id value = (i - 2 < [arguments count]) ? [arguments objectAtIndex:i - 2] : (id)[WebUndefined undefined];
            if (value == [NSNull null]) {
                value = nil;
            }
            setArgument(invocation, i, scriptType([signature getArgumentTypeAtIndex:i]), value);
        }
        [invocation invoke];
        return resultOf(invocation, scriptType([signature methodReturnType]));
    }
    case WKR_CLIENT_GET_KEY: {
        NSString *key = [entry->methods objectForKey:keyEntry(name)];
        return key ? [object valueForKey:key] : nil;
    }
    case WKR_CLIENT_SET_KEY: {
        NSString *key = [entry->methods objectForKey:keyEntry(name)];
        if (key != nil) {
            [object setValue:first forKey:key];
        }
        return nil;
    }
    case WKR_CLIENT_GET_UNDEFINED_KEY:
        return [object valueForUndefinedKey:name];
    case WKR_CLIENT_SET_UNDEFINED_KEY:
        [object setValue:first forUndefinedKey:name];
        return nil;
    case WKR_CLIENT_INVOKE_UNDEFINED:
        return [object respondsToSelector:@selector(invokeUndefinedMethodFromWebScript:withArguments:)]
            ? [object invokeUndefinedMethodFromWebScript:name withArguments:arguments] : nil;
    case WKR_CLIENT_INVOKE_DEFAULT:
        return [object respondsToSelector:@selector(invokeDefaultMethodWithArguments:)]
            ? [object invokeDefaultMethodWithArguments:arguments] : nil;
    case WKR_CLIENT_DESCRIBE:
        return [object description];
    case WKR_CLIENT_DOM_CALLBACK:
        if ([name isEqualToString:@"handleEvent:"] && [object respondsToSelector:@selector(handleEvent:)]) {
            [(id <DOMEventListener>)object handleEvent:first];
        } else if ([name isEqualToString:@"acceptNode:"] && [object respondsToSelector:@selector(acceptNode:)]) {
            return [NSNumber numberWithInt:[(id <DOMNodeFilter>)object acceptNode:first]];
        } else if ([name isEqualToString:@"lookupNamespaceURI:"] && [object respondsToSelector:@selector(lookupNamespaceURI:)]) {
            return [(id <DOMXPathNSResolver>)object lookupNamespaceURI:first];
        }
        return nil;
    }
    return nil;
}

static void handleClientCall(uint32_t viewID, WKRChannel *channel, WKRMessage *message)
{
    WKRReader *r = &message->body;
    WKRScriptView *state = [[scriptView(viewID, NO) retain] autorelease];
    uint32_t operation = WKRReadU32(r);
    uint32_t handle = WKRReadU32(r);
    NSString *name = stringFromReader(r);
    uint32_t i, count = WKRValueReadCount(r);
    NSMutableArray *arguments = [NSMutableArray array];
    WKRExport *entry = [[[state->exports objectForKey:numberKey(handle)] retain] autorelease];
    NSString *exception, *previous;
    id result = nil;
    WKRWriter w;

    for (i = 0; i < count && !r->failed; i++) {
        id value = readValue(r, state, viewID, 0);
        [arguments addObject:(value ? value : (id)[NSNull null])];
    }
    if (r->failed || entry == nil) {
        WKRChannelReplyStatus(channel, message, r->failed ? WKR_STATUS_BAD_MESSAGE : WKR_STATUS_FAILED);
        return;
    }

    previous = gException;    // calls nest when the method evaluates script
    gException = nil;
    @try {
        result = performClientCall(entry, operation, name, arguments);
    } @catch (NSException *e) {
        // as in WebKit, an Objective-C exception does not cross into the script
        NSLog(@"WebKit: exception in a method called from JavaScript: %@", e);
    }
    exception = [gException autorelease];
    gException = previous;

    // the view may have gone, and the channel with it, while the method ran
    if (WKRClientCurrentChannel() != channel) {
        return;    // the channel is gone, there is nobody to answer
    }
    if (scriptView(viewID, NO) != state) {
        WKRChannelReplyStatus(channel, message, WKR_STATUS_FAILED);
        return;
    }
    WKRChannelBeginReply(channel, &w, message, WKR_STATUS_OK);
    writeString(&w, exception);
    writeValue(&w, state, viewID, result, 0);
    WKRChannelSend(channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

static void handleReleaseClient(uint32_t viewID, WKRMessage *message)
{
    WKRReader *r = &message->body;
    WKRScriptView *state = scriptView(viewID, NO);
    uint32_t handle = WKRReadU32(r);
    uint32_t references = WKRReadU32(r);
    WKRExport *entry = [[[state->exports objectForKey:numberKey(handle)] retain] autorelease];
    if (r->failed || entry == nil) {
        return;
    }
    if (references < entry->references) {
        entry->references -= references;
        return;
    }
    [state->handles removeObjectForKey:[NSValue valueWithNonretainedObject:entry->object]];
    [state->exports removeObjectForKey:numberKey(handle)];
    if ([entry->object respondsToSelector:@selector(finalizeForWebScript)]) {
        [entry->object finalizeForWebScript];
    }
}

// webView:didClearWindowObject:forFrame:, or the older webView:windowScriptObjectAvailable:.
static void handleDidClearWindow(uint32_t viewID, NSView *hostView, WKRChannel *channel, WKRMessage *message)
{
    WebView *webView = (WebView *)hostView;
    WKRScriptView *state = scriptView(viewID, YES);
    BOOL isWebView = [hostView isKindOfClass:[WebView class]];
    id delegate = isWebView ? [webView frameLoadDelegate] : nil;
    WebFrame *frame = isWebView ? [[webView webViewState] _readFrame:&message->body] : nil;
    WebScriptObject *window = frame ? readValue(&message->body, state, viewID, 0) : nil;

    if (frame == nil || message->body.failed) {
        WKRChannelReplyStatus(channel, message, WKR_STATUS_BAD_MESSAGE);
        return;
    }

    if ([delegate respondsToSelector:@selector(webView:didClearWindowObject:forFrame:)]) {
        ((void (*)(id, SEL, id, id, id))objc_msgSend)(delegate, @selector(webView:didClearWindowObject:forFrame:),
            webView, window, frame);
    } else if (frame == [webView mainFrame] &&
               [delegate respondsToSelector:@selector(webView:windowScriptObjectAvailable:)]) {
        ((void (*)(id, SEL, id, id))objc_msgSend)(delegate, @selector(webView:windowScriptObjectAvailable:),
            webView, window);
    }
    if (WKRClientCurrentChannel() == channel) {
        WKRChannelReplyStatus(channel, message, WKR_STATUS_OK);
    }
}

BOOL WKRScriptHandleMessage(uint32_t viewID, NSView *hostView, WKRChannel *channel, WKRMessage *message)
{
    switch (message->msgID) {
    case WKR_MSG_SCRIPT_CLIENT_CALL:
        if (scriptView(viewID, NO) == nil) {
            WKRChannelReplyStatus(channel, message, WKR_STATUS_FAILED);
        } else {
            handleClientCall(viewID, channel, message);
        }
        return YES;
    case WKR_MSG_SCRIPT_RELEASE_CLIENT:
        if (scriptView(viewID, NO) != nil) {
            handleReleaseClient(viewID, message);
        }
        return YES;
    case WKR_MSG_SCRIPT_DID_CLEAR_WINDOW:
        handleDidClearWindow(viewID, hostView, channel, message);
        return YES;
    }
    return NO;
}

#pragma mark - The public API of the views

@implementation WebView (WKRScript)

- (WebScriptObject *)windowScriptObject
{
    uint32_t viewID = [[self _remoteView] _ensureRemoteView];
    if (viewID == 0) {
        return nil;
    }
    return windowProxy(scriptView(viewID, YES), viewID);
}

- (NSString *)stringByEvaluatingJavaScriptFromString:(NSString *)script
{
    id result = script ? WKRScriptRequest([self windowScriptObject], WKR_SCRIPT_EVAL_STRING, script, 0, nil) : nil;
    return [result isKindOfClass:[NSString class]] ? result : @"";
}

- (DOMDocument *)mainFrameDocument
{
    return [[self mainFrame] DOMDocument];
}

- (DOMRange *)selectedDOMRange
{
    return WKRWebViewInvoke(self, _cmd, nil);
}

- (NSSelectionAffinity)selectionAffinity
{
    return (NSSelectionAffinity)[WKRWebViewInvoke(self, _cmd, nil) intValue];
}

- (void)setSelectedDOMRange:(DOMRange *)range affinity:(NSSelectionAffinity)affinity
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(2, range, NUM(affinity)));
}

- (DOMCSSStyleDeclaration *)computedStyleForElement:(DOMElement *)element pseudoElement:(NSString *)pseudoElement
{
    return WKRWebViewInvoke(self, _cmd, WKRDOMArguments(2, element, pseudoElement));
}

- (DOMCSSStyleDeclaration *)styleDeclarationWithText:(NSString *)text
{
    return WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, text));
}

- (DOMCSSStyleDeclaration *)typingStyle
{
    return WKRWebViewInvoke(self, _cmd, nil);
}

- (void)setTypingStyle:(DOMCSSStyleDeclaration *)style
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, style));
}

- (void)applyStyle:(DOMCSSStyleDeclaration *)style
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, style));
}

- (void)replaceSelectionWithNode:(DOMNode *)node
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, node));
}

- (void)replaceSelectionWithText:(NSString *)text
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, text));
}

- (void)replaceSelectionWithMarkupString:(NSString *)markupString
{
    WKRWebViewInvoke(self, _cmd, WKRDOMArguments(1, markupString));
}

- (void)deleteSelection
{
    WKRWebViewInvoke(self, _cmd, nil);
}

@end

@implementation WebFrame (WKRScript)

- (WebScriptObject *)windowObject
{
    WebView *webView = [self webView];
    id window;
    if (self == [webView mainFrame]) {
        return [webView windowScriptObject];
    }
    window = WKRScriptRequest([webView windowScriptObject], WKR_SCRIPT_FRAME_WINDOW, nil, [self _frameID], nil);
    return [window isKindOfClass:[WebScriptObject class]] ? window : nil;
}

- (DOMDocument *)DOMDocument
{
    id document = WKRScriptRequest([[self webView] windowScriptObject], WKR_SCRIPT_FRAME_DOCUMENT, nil, [self _frameID], nil);
    return [document isKindOfClass:[DOMDocument class]] ? document : nil;
}

@end

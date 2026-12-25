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

// JavaScript for a hosted view: the client's operations on script objects, carried out with the
// real WebScriptObject, and stand-ins for the client's objects that scripts use. ARC.

#import "WKRHostedView.h"
#import "WKRHandleTable.h"
#import "WKRRunnerDOM.h"
#import <AppKit/AppKit.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include "WKRValue.h"

#pragma clang diagnostic ignored "-Wdeprecated-declarations"

#define WKR_SCRIPT_TIMEOUT_MS 10000u
// A client method may run a modal panel; the channel notices if the client dies.
#define WKR_CLIENT_CALL_TIMEOUT_MS (24u * 60u * 60u * 1000u)

@interface WKRHostedView (ScriptPrivate)
- (WKRHandleTable *)_handleTable;
- (id)_callClient:(uint32_t)operation handle:(uint32_t)handle name:(NSString *)name arguments:(NSArray *)arguments;
- (void)_releaseClientHandle:(uint32_t)handle references:(uint32_t)references;
@end

#pragma mark - The stand-in of a client object

// Each interface gets a subclass, as the bridge looks up methods once per class. Only what the
// client listed (exported by its WebScripting methods) is visible under those names.
@interface WKRClientStub : NSObject {
@public
    __weak WKRHostedView *host;
    uint32_t handle;
    uint32_t references;
    uint32_t flags;
}
@end

static char kScriptNamesKey;    // class -> selector name -> method name the client listed
static char kKeyNamesKey;       // class -> exported keys

@implementation WKRClientStub

- (void)dealloc
{
    [host _releaseClientHandle:handle references:references];
}

// The names the client listed for a method are in selector form, as WebKit compares them (WKRScript.m).
+ (NSString *)webScriptNameForSelector:(SEL)selector
{
    return objc_getAssociatedObject(self, &kScriptNamesKey)[NSStringFromSelector(selector)];
}

+ (BOOL)isSelectorExcludedFromWebScript:(SEL)selector
{
    return [self webScriptNameForSelector:selector] == nil;
}

// Only the keys the client listed; WebKit's default for any class excludes every key.
+ (BOOL)isKeyExcludedFromWebScript:(const char *)name
{
    NSString *key = name ? [NSString stringWithUTF8String:name] : nil;
    return key == nil || ![objc_getAssociatedObject(self, &kKeyNamesKey) containsObject:key];
}

- (NSArray *)attributeKeys
{
    return objc_getAssociatedObject([self class], &kKeyNamesKey) ?: @[];
}

- (id)valueForKey:(NSString *)key
{
    if ([[self attributeKeys] containsObject:key]) {
        return [host _callClient:WKR_CLIENT_GET_KEY handle:handle name:key arguments:@[]];
    }
    return [super valueForKey:key];
}

- (void)setValue:(id)value forKey:(NSString *)key
{
    if ([[self attributeKeys] containsObject:key]) {
        [host _callClient:WKR_CLIENT_SET_KEY handle:handle name:key arguments:@[ value ?: [NSNull null] ]];
        return;
    }
    [super setValue:value forKey:key];
}

- (id)valueForUndefinedKey:(NSString *)key
{
    if (flags & WKR_OBJECT_UNDEFINED_KEY) {
        return [host _callClient:WKR_CLIENT_GET_UNDEFINED_KEY handle:handle name:key arguments:@[]];
    }
    return [super valueForUndefinedKey:key];
}

- (void)setValue:(id)value forUndefinedKey:(NSString *)key
{
    if (flags & WKR_OBJECT_UNDEFINED_KEY) {
        [host _callClient:WKR_CLIENT_SET_UNDEFINED_KEY handle:handle name:key arguments:@[ value ?: [NSNull null] ]];
        return;
    }
    [super setValue:value forUndefinedKey:key];
}

// The DOM protocols a client's object can adopt: DOMEventListener, DOMNodeFilter and DOMXPathNSResolver.
- (void)handleEvent:(DOMEvent *)event
{
    [host _callClient:WKR_CLIENT_DOM_CALLBACK handle:handle name:NSStringFromSelector(_cmd) arguments:@[ event ]];
}

- (short)acceptNode:(DOMNode *)node
{
    id result = [host _callClient:WKR_CLIENT_DOM_CALLBACK handle:handle name:NSStringFromSelector(_cmd) arguments:@[ node ]];
    return [result isKindOfClass:[NSNumber class]] ? [result shortValue] : DOM_FILTER_REJECT;
}

- (NSString *)lookupNamespaceURI:(NSString *)prefix
{
    id result = [host _callClient:WKR_CLIENT_DOM_CALLBACK handle:handle name:NSStringFromSelector(_cmd) arguments:@[ prefix ?: @"" ]];
    return [result isKindOfClass:[NSString class]] ? result : nil;
}

- (NSString *)description
{
    id result = [host _callClient:WKR_CLIENT_DESCRIBE handle:handle name:@"" arguments:@[]];
    return [result isKindOfClass:[NSString class]] ? result : @"";
}

@end

static id invokeStub(WKRClientStub *stub, NSString *name, NSArray *arguments)
{
    return [stub->host _callClient:WKR_CLIENT_INVOKE handle:stub->handle name:name arguments:arguments];
}

#define ARG(a) ((a) ?: (id)[NSNull null])

// A block implementing a method of count arguments that forwards to the client.
static id trampoline(NSString *name, uint32_t count)
{
    switch (count) {
    case 0: return ^id(WKRClientStub *s) { return invokeStub(s, name, @[]); };
    case 1: return ^id(WKRClientStub *s, id a) { return invokeStub(s, name, @[ ARG(a) ]); };
    case 2: return ^id(WKRClientStub *s, id a, id b) { return invokeStub(s, name, @[ ARG(a), ARG(b) ]); };
    case 3: return ^id(WKRClientStub *s, id a, id b, id c) { return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c) ]); };
    case 4: return ^id(WKRClientStub *s, id a, id b, id c, id d) { return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d) ]); };
    case 5: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e) ]); };
    case 6: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e, id f) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e), ARG(f) ]); };
    case 7: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e, id f, id g) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e), ARG(f), ARG(g) ]); };
    case 8: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e, id f, id g, id h) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e), ARG(f), ARG(g), ARG(h) ]); };
    case 9: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e, id f, id g, id h, id i) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e), ARG(f), ARG(g), ARG(h), ARG(i) ]); };
    case 10: return ^id(WKRClientStub *s, id a, id b, id c, id d, id e, id f, id g, id h, id i, id j) {
        return invokeStub(s, name, @[ ARG(a), ARG(b), ARG(c), ARG(d), ARG(e), ARG(f), ARG(g), ARG(h), ARG(i), ARG(j) ]); };
    }
    return nil;
}

static Class stubClass(uint32_t flags, NSArray *methodNames, NSArray *methodCounts, NSArray *keys)
{
    static NSMutableDictionary<NSString *, Class> *classes;
    static unsigned serial;
    NSString *signature = [NSString stringWithFormat:@"%u %@ %@ %@", flags, methodNames, methodCounts, keys];
    Class c = classes[signature];
    if (c != Nil) {
        return c;
    }
    c = objc_allocateClassPair([WKRClientStub class], [NSString stringWithFormat:@"WKRClientStub%u", ++serial].UTF8String, 0);
    NSMutableDictionary *scriptNames = [NSMutableDictionary dictionary];
    for (NSUInteger i = 0; i < methodNames.count; i++) {
        uint32_t count = [methodCounts[i] unsignedIntValue];
        id block = trampoline(methodNames[i], count);
        if (block == nil) {
            continue;
        }
        NSMutableString *selector = [NSMutableString stringWithFormat:@"wkrMethod%lu", (unsigned long)i];
        NSMutableString *types = [NSMutableString stringWithString:@"@@:"];
        for (uint32_t a = 0; a < count; a++) {
            [selector appendString:@":"];
            [types appendString:@"@"];
        }
        class_addMethod(c, NSSelectorFromString(selector), imp_implementationWithBlock(block), types.UTF8String);
        scriptNames[selector] = methodNames[i];
    }
    if (flags & WKR_OBJECT_UNDEFINED_METHOD) {
        id block = ^id(WKRClientStub *s, NSString *name, NSArray *arguments) {
            return [s->host _callClient:WKR_CLIENT_INVOKE_UNDEFINED handle:s->handle name:name arguments:arguments ?: @[]];
        };
        class_addMethod(c, NSSelectorFromString(@"invokeUndefinedMethodFromWebScript:withArguments:"),
                        imp_implementationWithBlock(block), "@@:@@");
    }
    if (flags & WKR_OBJECT_DEFAULT_METHOD) {
        id block = ^id(WKRClientStub *s, NSArray *arguments) {
            return [s->host _callClient:WKR_CLIENT_INVOKE_DEFAULT handle:s->handle name:@"" arguments:arguments ?: @[]];
        };
        class_addMethod(c, NSSelectorFromString(@"invokeDefaultMethodWithArguments:"), imp_implementationWithBlock(block), "@@:@");
    }
    objc_registerClassPair(c);
    objc_setAssociatedObject(c, &kScriptNamesKey, scriptNames, OBJC_ASSOCIATION_RETAIN);
    objc_setAssociatedObject(c, &kKeyNamesKey, keys, OBJC_ASSOCIATION_RETAIN);
    if (classes == nil) {
        classes = [NSMutableDictionary new];
    }
    classes[signature] = c;
    return c;
}

#pragma mark - Values

static NSString *stringFromBytes(const uint8_t *bytes, uint32_t length)
{
    return [[NSString alloc] initWithBytes:(bytes ? (const void *)bytes : "") length:length encoding:NSUTF8StringEncoding];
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
    NSData *data = [string dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
    if (data == nil) {
        WKRWriteNullBytes(w);
    } else {
        WKRWriteBytes(w, data.bytes ?: "", (uint32_t)data.length);
    }
}

// The class of a script object and its superclasses, for the client to pick its proxy class.
static NSString *classNames(id object)
{
    NSMutableArray *names = [NSMutableArray array];
    for (Class c = [object class]; c != Nil && c != [NSObject class]; c = class_getSuperclass(c)) {
        [names addObject:NSStringFromClass(c)];
    }
    return [names componentsJoinedByString:@":"];
}

static void writeValue(WKRWriter *w, WKRHostedView *view, id value, unsigned depth)
{
    if (value == nil || value == [NSNull null]) {
        WKRValueWriteNull(w);    // nil is JavaScript's null as WebScriptObject returns it
    } else if ([value isKindOfClass:[WebUndefined class]] || depth >= WKR_VALUE_MAX_DEPTH) {
        WKRValueWriteUndefined(w);
    } else if (value == (__bridge id)kCFBooleanTrue || value == (__bridge id)kCFBooleanFalse) {
        WKRValueWriteBool(w, value == (__bridge id)kCFBooleanTrue);
    } else if ([value isKindOfClass:[NSNumber class]]) {
        WKRValueWriteNumber(w, [value doubleValue]);
    } else if ([value isKindOfClass:[NSString class]]) {
        NSData *data = [value dataUsingEncoding:NSUTF8StringEncoding allowLossyConversion:YES];
        WKRValueWriteString(w, data.bytes, (uint32_t)data.length);
    } else if ([value isKindOfClass:[NSDate class]]) {
        WKRValueWriteDate(w, [value timeIntervalSinceReferenceDate]);
    } else if ([value isKindOfClass:[NSArray class]]) {
        WKRValueWriteArray(w, (uint32_t)[value count]);
        for (id element in value) {
            writeValue(w, view, element, depth + 1);
        }
    } else if ([value isKindOfClass:[NSDictionary class]]) {    // of WKR_SCRIPT_DOM_INVOKE
        WKRValueWriteDictionary(w, (uint32_t)[value count]);
        for (NSString *key in value) {
            writeString(w, key);
            writeValue(w, view, value[key], depth + 1);
        }
    } else if ([value isKindOfClass:[WKRClientStub class]]) {
        WKRValueWriteRef(w, ((WKRClientStub *)value)->handle);
    } else if ([value isKindOfClass:[WebScriptObject class]]) {
        if (value == view.webView.windowScriptObject) {
            WKRValueWriteRef(w, 0);
        } else {
            WKRValueWriteObject(w, [view._handleTable handleByRetainingObject:value], classNames(value).UTF8String, 0, 0);
            WKRWriteU32(w, 0);    // no keys
        }
    } else {
        WKRValueWriteUndefined(w);
    }
}

// Values from the client: null is NSNull, undefined WebUndefined, as the bridge converts them back.
static id readValue(WKRReader *r, WKRHostedView *view, unsigned depth)
{
    WKRValue item;
    if (!WKRValueRead(r, &item, depth)) {
        return nil;
    }
    switch (item.tag) {
    case WKR_VALUE_UNDEFINED:
        return [WebUndefined undefined];
    case WKR_VALUE_BOOL:
        return item.number != 0 ? (__bridge id)kCFBooleanTrue : (__bridge id)kCFBooleanFalse;
    case WKR_VALUE_NUMBER:
        return @(item.number);
    case WKR_VALUE_DATE:
        return [NSDate dateWithTimeIntervalSinceReferenceDate:item.number];
    case WKR_VALUE_STRING:
        return stringFromBytes(item.string, item.length);
    case WKR_VALUE_ARRAY: {
        NSMutableArray *array = [NSMutableArray array];
        for (uint32_t i = 0; i < item.count && !r->failed; i++) {
            [array addObject:readValue(r, view, depth + 1) ?: [NSNull null]];
        }
        return array;
    }
    case WKR_VALUE_DICTIONARY: {
        NSMutableDictionary *dictionary = [NSMutableDictionary dictionary];
        for (uint32_t i = 0; i < item.count && !r->failed; i++) {
            NSString *key = stringFromReader(r);
            id element = readValue(r, view, depth + 1) ?: [NSNull null];
            if (key != nil) {
                dictionary[key] = element;
            }
        }
        return dictionary;
    }
    case WKR_VALUE_OBJECT: {
        NSMutableArray *names = [NSMutableArray array];
        NSMutableArray *counts = [NSMutableArray array];
        NSMutableArray *keys = [NSMutableArray array];
        for (uint32_t i = 0; i < item.count && !r->failed; i++) {
            NSString *name = stringFromReader(r);
            uint32_t count = WKRReadU32(r);
            if (name != nil) {
                [names addObject:name];
                [counts addObject:@(count)];
            }
        }
        uint32_t keyCount = WKRValueReadCount(r);
        for (uint32_t i = 0; i < keyCount && !r->failed; i++) {
            NSString *key = stringFromReader(r);
            if (key != nil) {
                [keys addObject:key];
            }
        }
        if (r->failed) {
            return nil;
        }
        WKRHandleTable *table = view._handleTable;
        WKRClientStub *stub = [table clientObjectForHandle:item.handle];
        if (stub == nil) {
            stub = [stubClass(item.flags, names, counts, keys) new];
            stub->host = view;
            stub->handle = item.handle;
            stub->flags = item.flags;
            [table setClientObject:stub forHandle:item.handle];
        }
        stub->references++;
        return stub;
    }
    case WKR_VALUE_REF:
        return item.handle == 0 ? view.webView.windowScriptObject : [view._handleTable objectForHandle:item.handle];
    default:
        return [NSNull null];
    }
}

#pragma mark -

@implementation WKRHostedView (Script)

- (WKRHandleTable *)_handleTable
{
    static char key;
    WKRHandleTable *table = objc_getAssociatedObject(self, &key);
    if (table == nil) {
        table = [WKRHandleTable new];
        objc_setAssociatedObject(self, &key, table, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return table;
}

- (void)_releaseClientHandle:(uint32_t)handle references:(uint32_t)references
{
    if (self.channel == NULL) {
        return;
    }
    WKRWriter w;
    WKRChannelBeginMessage(self.channel, &w, self.viewID, 0);
    WKRWriteU32(&w, handle);
    WKRWriteU32(&w, references);
    WKRChannelSend(self.channel, WKR_MSG_SCRIPT_RELEASE_CLIENT, &w, MACH_PORT_NULL, 0);
}

- (id)_callClient:(uint32_t)operation handle:(uint32_t)handle name:(NSString *)name arguments:(NSArray *)arguments
{
    WKRChannel *channel = self.channel;
    if (channel == NULL || !NSThread.isMainThread) {
        return nil;
    }
    WKRWriter w;
    uint32_t serial = WKRChannelBeginMessage(channel, &w, self.viewID, WKR_FLAG_WANTS_REPLY);
    WKRWriteU32(&w, operation);
    WKRWriteU32(&w, handle);
    writeString(&w, name);
    WKRWriteU32(&w, (uint32_t)arguments.count);
    for (id argument in arguments) {
        writeValue(&w, self, argument, 0);
    }
    WKRMessage reply;
    if (WKRChannelSendSync(channel, WKR_MSG_SCRIPT_CLIENT_CALL, &w, MACH_PORT_NULL, 0, serial, WKR_CLIENT_CALL_TIMEOUT_MS, &reply) != 0) {
        return nil;
    }
    id result = nil;
    NSString *exception = nil;
    if (WKRReadI32(&reply.body) == WKR_STATUS_OK && !reply.body.failed) {
        exception = stringFromReader(&reply.body);
        result = readValue(&reply.body, self, 0);
    }
    WKRMessageDispose(&reply);
    if (exception != nil) {
        [WebScriptObject throwException:exception];
    }
    return result;
}

- (id)_performScript:(uint32_t)operation on:(WebScriptObject *)target handle:(uint32_t)handle name:(NSString *)name
               index:(uint32_t)index arguments:(NSArray *)arguments
{
    id first = arguments.count > 0 ? arguments[0] : nil;
    switch (operation) {
    case WKR_SCRIPT_EVAL_STRING:
        return handle == 0 ? [self.webView stringByEvaluatingJavaScriptFromString:name] : [target evaluateWebScript:name];
    case WKR_SCRIPT_EVAL:
        return [target evaluateWebScript:name];
    case WKR_SCRIPT_CALL_METHOD:
        return [target callWebScriptMethod:name withArguments:arguments];
    case WKR_SCRIPT_GET_KEY:
        @try {
            return [target valueForKey:name];
        } @catch (NSException *e) {
            // the key is undefined: the client looks in its proxy, as WebScriptObject does
            return [WebUndefined undefined];
        }
    case WKR_SCRIPT_SET_KEY:
        [target setValue:first forKey:name];
        return nil;
    case WKR_SCRIPT_REMOVE_KEY:
        [target removeWebScriptKey:name];
        return nil;
    case WKR_SCRIPT_GET_INDEX:
        return [target webScriptValueAtIndex:index];
    case WKR_SCRIPT_SET_INDEX:
        [target setWebScriptValueAtIndex:index value:first];
        return nil;
    case WKR_SCRIPT_DESCRIBE:
        return [target stringRepresentation];
    case WKR_SCRIPT_DOM_INVOKE:
        return WKRRunnerInvokeDOM(self, target, name, arguments);
    case WKR_SCRIPT_VIEW_INVOKE:
        return WKRRunnerInvokeDOM(self, self.webView, name, arguments);
    case WKR_SCRIPT_FRAME_WINDOW:
        return [self frameWithIdentifier:index].windowObject;
    case WKR_SCRIPT_FRAME_DOCUMENT:
        return [self frameWithIdentifier:index].DOMDocument;
    }
    return nil;
}

- (void)_handleScriptCall:(WKRMessage *)message
{
    WKRReader *r = &message->body;
    uint32_t operation = WKRReadU32(r);
    uint32_t handle = WKRReadU32(r);
    NSString *name = stringFromReader(r);
    uint32_t index = WKRReadU32(r);
    uint32_t count = WKRValueReadCount(r);
    NSMutableArray *arguments = [NSMutableArray array];
    for (uint32_t i = 0; i < count && !r->failed; i++) {
        [arguments addObject:readValue(r, self, 0) ?: [NSNull null]];
    }
    if (r->failed) {
        WKRChannelReplyStatus(self.channel, message, WKR_STATUS_BAD_MESSAGE);
        return;
    }
    WebScriptObject *target = handle == 0 ? self.webView.windowScriptObject : [self._handleTable objectForHandle:handle];
    if (target == nil) {
        WKRChannelReplyStatus(self.channel, message, WKR_STATUS_FAILED);
        return;
    }
    id result = nil;
    @try {
        result = [self _performScript:operation on:target handle:handle name:name ?: @"" index:index arguments:arguments];
    } @catch (NSException *e) {
        NSLog(@"WebKitRunner: script operation %u failed: %@", operation, e);
        result = [WebUndefined undefined];
    }
    if (self.channel == NULL) {
        return;    // closed while the script ran
    }
    WKRWriter w;
    WKRRunnerSendCookies();
    WKRChannelBeginReply(self.channel, &w, message, WKR_STATUS_OK);
    writeValue(&w, self, result, 0);
    WKRChannelSend(self.channel, WKR_MSG_REPLY, &w, MACH_PORT_NULL, 0);
}

- (BOOL)handleScriptMessage:(WKRMessage *)message
{
    switch (message->msgID) {
    case WKR_MSG_SCRIPT_CALL:
        [self _handleScriptCall:message];
        return YES;
    case WKR_MSG_SCRIPT_RELEASE: {
        uint32_t handle = WKRReadU32(&message->body);
        uint32_t references = WKRReadU32(&message->body);
        if (!message->body.failed) {
            [self._handleTable releaseHandle:handle references:references];
        }
        return YES;
    }
    }
    return NO;
}

// WebFrameLoadDelegate (the hosted view is the WebView's): the client adds its objects now.
- (void)webView:(WebView *)sender didClearWindowObject:(WebScriptObject *)windowObject forFrame:(WebFrame *)frame
{
    WKRChannel *channel = self.channel;
    if (channel == NULL) {
        return;
    }
    WKRWriter w;
    uint32_t serial = WKRChannelBeginMessage(channel, &w, self.viewID, WKR_FLAG_WANTS_REPLY);
    [self writeFrame:frame to:&w];
    writeValue(&w, self, windowObject, 0);
    WKRMessage reply;
    if (WKRChannelSendSync(channel, WKR_MSG_SCRIPT_DID_CLEAR_WINDOW, &w, MACH_PORT_NULL, 0, serial, WKR_SCRIPT_TIMEOUT_MS, &reply) == 0) {
        WKRMessageDispose(&reply);
    }
}

@end

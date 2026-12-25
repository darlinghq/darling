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

#import <WebKit/WKUserContentController.h>
#import "WKWebViewBackend.h"
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

@implementation WKUserContentController {
    NSMutableArray<WKUserScript *> *_userScripts;
    NSMutableDictionary<NSString *, id <WKScriptMessageHandler>> *_handlers;
}

- (instancetype)init {
    if ((self = [super init])) {
        _userScripts = [NSMutableArray new];
        _handlers = [NSMutableDictionary new];
    }
    return self;
}

- (NSArray<WKUserScript *> *)userScripts {
    return [_userScripts copy];
}

- (void)addUserScript:(WKUserScript *)userScript {
    [_userScripts addObject:userScript];
}

- (void)removeAllUserScripts {
    [_userScripts removeAllObjects];
}

- (void)addScriptMessageHandler:(id <WKScriptMessageHandler>)scriptMessageHandler name:(NSString *)name {
    if (_handlers[name]) {
        [NSException raise:NSInvalidArgumentException format:@"Attempt to add script message handler with name '%@' when one already exists.", name];
    }
    _handlers[name] = scriptMessageHandler;
}

- (void)removeScriptMessageHandlerForName:(NSString *)name {
    [_handlers removeObjectForKey:name];
}

- (void)removeAllScriptMessageHandlers {
    [_handlers removeAllObjects];
}

- (NSDictionary<NSString *, id <WKScriptMessageHandler>> *)scriptMessageHandlers {
    return [_handlers copy];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#else

// The 32-bit slice has the fragile Objective-C runtime (no instance variables beyond the public
// header's, which has none) and manual reference counting: the values are associated objects.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#import <objc/runtime.h>

static char kScripts, kHandlers;

@implementation WKUserContentController

- (instancetype)init {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &kScripts, [NSMutableArray array], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &kHandlers, [NSMutableDictionary dictionary], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

- (void)_wkr_changed {
    [[NSNotificationCenter defaultCenter] postNotificationName:WKRUserContentControllerDidChangeNotification object:self];
}

- (NSArray *)userScripts {
    return [[objc_getAssociatedObject(self, &kScripts) copy] autorelease];
}

- (void)addUserScript:(WKUserScript *)userScript {
    [objc_getAssociatedObject(self, &kScripts) addObject:userScript];
    [self _wkr_changed];
}

- (void)removeAllUserScripts {
    [objc_getAssociatedObject(self, &kScripts) removeAllObjects];
    [self _wkr_changed];
}

- (void)addScriptMessageHandler:(id <WKScriptMessageHandler>)scriptMessageHandler name:(NSString *)name {
    NSMutableDictionary *handlers = objc_getAssociatedObject(self, &kHandlers);
    if ([handlers objectForKey:name]) {
        [NSException raise:NSInvalidArgumentException format:@"Attempt to add script message handler with name '%@' when one already exists.", name];
    }
    [handlers setObject:scriptMessageHandler forKey:name];
    [self _wkr_changed];
}

- (void)removeScriptMessageHandlerForName:(NSString *)name {
    [objc_getAssociatedObject(self, &kHandlers) removeObjectForKey:name];
    [self _wkr_changed];
}

- (void)removeAllScriptMessageHandlers {
    [objc_getAssociatedObject(self, &kHandlers) removeAllObjects];
    [self _wkr_changed];
}

- (NSDictionary *)scriptMessageHandlers {
    return [[objc_getAssociatedObject(self, &kHandlers) copy] autorelease];
}

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif

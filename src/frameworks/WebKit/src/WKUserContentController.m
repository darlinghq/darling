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
#import <WebKit/WKContentRuleList.h>
#import "WKWebViewBackend.h"
#import <objc/runtime.h>

static char scriptsKey, worldsKey, pageHandlersKey, ruleListsKey;

#if __has_feature(objc_arc)
#define WK_AUTORELEASE(value) (value)
#else
#define WK_AUTORELEASE(value) [(value) autorelease]
#endif

@implementation WKUserContentController

- (instancetype)init {
    if ((self = [super init])) {
        objc_setAssociatedObject(self, &scriptsKey, [NSMutableArray array], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &worldsKey, [NSMapTable strongToStrongObjectsMapTable], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &pageHandlersKey, [NSMutableDictionary dictionary], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(self, &ruleListsKey, [NSMutableDictionary dictionary], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    return self;
}

+ (BOOL)supportsSecureCoding { return YES; }

// Registrations belong to the live controller. An archived configuration has no handlers to restore.
- (void)encodeWithCoder:(NSCoder *)coder {}
- (instancetype)initWithCoder:(NSCoder *)coder { return [self init]; }

- (void)_contentChanged {
    [[NSNotificationCenter defaultCenter] postNotificationName:WKRUserContentControllerDidChangeNotification object:self];
}

- (NSArray<WKUserScript *> *)userScripts {
    return WK_AUTORELEASE([objc_getAssociatedObject(self, &scriptsKey) copy]);
}

- (void)addUserScript:(WKUserScript *)userScript {
    [objc_getAssociatedObject(self, &scriptsKey) addObject:userScript];
    [self _contentChanged];
}

- (void)removeAllUserScripts {
    [objc_getAssociatedObject(self, &scriptsKey) removeAllObjects];
    [self _contentChanged];
}

- (NSMutableDictionary *)_handlersForWorld:(WKContentWorld *)world creating:(BOOL)creating {
    if (!world || world == [WKContentWorld pageWorld]) {
        return objc_getAssociatedObject(self, &pageHandlersKey);
    }
    NSMapTable *worlds = objc_getAssociatedObject(self, &worldsKey);
    NSMutableDictionary *handlers = [worlds objectForKey:world];
    if (!handlers && creating) {
        handlers = [NSMutableDictionary dictionary];
        [worlds setObject:handlers forKey:world];
    }
    return handlers;
}

- (void)_addHandler:(id)handler world:(WKContentWorld *)world name:(NSString *)name {
    if (!name.length || !handler) {
        [NSException raise:NSInvalidArgumentException format:@"A script message handler needs a nonempty name and a handler."];
    }
    NSMutableDictionary *handlers = [self _handlersForWorld:world creating:YES];
    if ([handlers objectForKey:name]) {
        [NSException raise:NSInvalidArgumentException format:@"A script message handler named '%@' already exists in this content world.", name];
    }
    [handlers setObject:handler forKey:name];
    [self _contentChanged];
}

- (void)addScriptMessageHandler:(id<WKScriptMessageHandler>)handler name:(NSString *)name {
    [self _addHandler:handler world:nil name:name];
}

- (void)addScriptMessageHandler:(id<WKScriptMessageHandler>)handler contentWorld:(WKContentWorld *)world name:(NSString *)name {
    [self _addHandler:handler world:world name:name];
}

- (void)addScriptMessageHandlerWithReply:(id<WKScriptMessageHandlerWithReply>)handler contentWorld:(WKContentWorld *)world name:(NSString *)name {
    [self _addHandler:handler world:world name:name];
}

- (void)_removeHandlerForName:(NSString *)name world:(WKContentWorld *)world {
    NSMutableDictionary *handlers = [self _handlersForWorld:world creating:NO];
    [handlers removeObjectForKey:name];
    if (world && world != [WKContentWorld pageWorld] && handlers.count == 0) {
        [objc_getAssociatedObject(self, &worldsKey) removeObjectForKey:world];
    }
    [self _contentChanged];
}

- (void)removeScriptMessageHandlerForName:(NSString *)name {
    [self _removeHandlerForName:name world:nil];
}

- (void)removeScriptMessageHandlerForName:(NSString *)name contentWorld:(WKContentWorld *)world {
    [self _removeHandlerForName:name world:world];
}

- (void)removeAllScriptMessageHandlersFromContentWorld:(WKContentWorld *)world {
    [[self _handlersForWorld:world creating:NO] removeAllObjects];
    [objc_getAssociatedObject(self, &worldsKey) removeObjectForKey:world];
    [self _contentChanged];
}

- (void)removeAllScriptMessageHandlers {
    [objc_getAssociatedObject(self, &pageHandlersKey) removeAllObjects];
    [objc_getAssociatedObject(self, &worldsKey) removeAllObjects];
    [self _contentChanged];
}

- (NSDictionary<NSString *, id<WKScriptMessageHandler>> *)scriptMessageHandlers {
    // Older engines only deliver messages from the page world and cannot return a reply.
    NSMutableDictionary *handlers = [NSMutableDictionary dictionary];
    NSDictionary *pageHandlers = [self _handlersForWorld:nil creating:NO];
    for (NSString *name in pageHandlers) {
        id handler = [pageHandlers objectForKey:name];
        if ([handler respondsToSelector:@selector(userContentController:didReceiveScriptMessage:)]) {
            [handlers setObject:handler forKey:name];
        }
    }
    return WK_AUTORELEASE([handlers copy]);
}

- (void)addContentRuleList:(WKContentRuleList *)contentRuleList {
    [objc_getAssociatedObject(self, &ruleListsKey) setObject:contentRuleList forKey:contentRuleList.identifier];
    [self _contentChanged];
}

- (void)removeContentRuleList:(WKContentRuleList *)contentRuleList {
    [objc_getAssociatedObject(self, &ruleListsKey) removeObjectForKey:contentRuleList.identifier];
    [self _contentChanged];
}

- (void)removeAllContentRuleLists {
    [objc_getAssociatedObject(self, &ruleListsKey) removeAllObjects];
    [self _contentChanged];
}

@end

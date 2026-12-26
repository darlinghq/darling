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

#import "WKRCookies.h"

// The changes are a property list, a dictionary:
//   kSet        the properties of the cookies set
//   kDeleted    the properties of the cookies deleted
//   kEverything present if the receiver must delete all cookies it has first
//   kPolicy     the cookie accept policy, if it changed
static NSString *const kSet = @"Set";
static NSString *const kDeleted = @"Deleted";
static NSString *const kEverything = @"Everything";
static NSString *const kPolicy = @"Policy";

static NSMutableDictionary *gKnown;     // identity -> properties, as both sides have them
static NSNumber *gKnownPolicy;

@interface WKRCookieObserver : NSObject {
@public
    void (*changed)(void);
}
- (void)cookiesChanged:(NSNotification *)notification;
@end

@implementation WKRCookieObserver
- (void)cookiesChanged:(NSNotification *)notification {
    (void)notification;
    changed();
}
@end

void WKRCookiesObserve(void (*changed)(void)) {
    static WKRCookieObserver *observer;
    if (observer == nil) {
        observer = [[WKRCookieObserver alloc] init];
        observer->changed = changed;
        [[NSNotificationCenter defaultCenter] addObserver:observer selector:@selector(cookiesChanged:)
            name:NSHTTPCookieManagerCookiesChangedNotification object:[NSHTTPCookieStorage sharedHTTPCookieStorage]];
    }
}

// A cookie is replaced by one of the same name, domain and path (RFC 6265, section 5.3).
static NSArray *identityOf(NSDictionary *properties) {
    id domain = [properties objectForKey:NSHTTPCookieDomain];
    id path = [properties objectForKey:NSHTTPCookiePath];
    id name = [properties objectForKey:NSHTTPCookieName];
    return [NSArray arrayWithObjects:(domain != nil ? domain : @""), (path != nil ? path : @""), (name != nil ? name : @""), nil];
}

// The properties of a cookie, in the types of a property list.
static NSDictionary *plainProperties(NSHTTPCookie *cookie) {
    NSDictionary *properties = [cookie properties];
    NSMutableDictionary *plain = [NSMutableDictionary dictionary];
    NSArray *keys = [properties allKeys];
    NSUInteger i, count = [keys count];
    for (i = 0; i < count; i++) {
        id key = [keys objectAtIndex:i];
        id value = [properties objectForKey:key];
        if ([value isKindOfClass:[NSURL class]]) {
            value = [value absoluteString];
        } else if (![value isKindOfClass:[NSString class]] && ![value isKindOfClass:[NSNumber class]]
            && ![value isKindOfClass:[NSDate class]]) {
            value = [value description];
        }
        if (value != nil) {
            [plain setObject:value forKey:key];
        }
    }
    return plain;
}

NSData *WKRCookiesTakeChanges(BOOL everything) {
    NSHTTPCookieStorage *storage = [NSHTTPCookieStorage sharedHTTPCookieStorage];
    NSNumber *policy = [NSNumber numberWithInt:(int)[storage cookieAcceptPolicy]];
    NSMutableDictionary *current = [NSMutableDictionary dictionary];
    NSMutableDictionary *changes = [NSMutableDictionary dictionary];
    NSMutableArray *set = [NSMutableArray array], *deleted = [NSMutableArray array];
    NSArray *cookies = [storage cookies], *identities;
    NSUInteger i, count;

    if (everything) {
        [gKnown release];
        gKnown = nil;
        [gKnownPolicy release];
        gKnownPolicy = nil;
        [changes setObject:[NSNumber numberWithInt:1] forKey:kEverything];
    }
    count = [cookies count];
    for (i = 0; i < count; i++) {
        NSDictionary *properties = plainProperties([cookies objectAtIndex:i]);
        NSArray *identity = identityOf(properties);
        [current setObject:properties forKey:identity];
        if (![[gKnown objectForKey:identity] isEqual:properties]) {
            [set addObject:properties];
        }
    }
    identities = [gKnown allKeys];
    count = [identities count];
    for (i = 0; i < count; i++) {
        if ([current objectForKey:[identities objectAtIndex:i]] == nil) {
            [deleted addObject:[gKnown objectForKey:[identities objectAtIndex:i]]];
        }
    }
    [gKnown release];
    gKnown = [current retain];
    if ([set count] != 0) {
        [changes setObject:set forKey:kSet];
    }
    if ([deleted count] != 0) {
        [changes setObject:deleted forKey:kDeleted];
    }
    if (![gKnownPolicy isEqual:policy]) {
        [changes setObject:policy forKey:kPolicy];
        [gKnownPolicy release];
        gKnownPolicy = [policy retain];
    }
    return [changes count] == 0 ? nil
        : [NSPropertyListSerialization dataFromPropertyList:changes format:NSPropertyListBinaryFormat_v1_0 errorDescription:NULL];
}

static NSArray *arrayOf(NSDictionary *changes, NSString *key) {
    id value = [changes objectForKey:key];
    return [value isKindOfClass:[NSArray class]] ? value : nil;
}

void WKRCookiesApplyChanges(NSData *data) {
    NSHTTPCookieStorage *storage = [NSHTTPCookieStorage sharedHTTPCookieStorage];
    NSDictionary *changes = data == nil ? nil : [NSPropertyListSerialization propertyListFromData:data
        mutabilityOption:NSPropertyListImmutable format:NULL errorDescription:NULL];
    NSArray *entries;
    NSUInteger i, count;
    id policy;

    if (![changes isKindOfClass:[NSDictionary class]]) {
        return;
    }
    if (gKnown == nil) {
        gKnown = [[NSMutableDictionary alloc] init];
    }
    // What is applied is known to both sides before the storage tells of the change, so it is not sent back. The policy
    // comes first, as it could refuse the cookies; it applies to those of the web, which these no longer are.
    [storage setCookieAcceptPolicy:NSHTTPCookieAcceptPolicyAlways];
    if ([changes objectForKey:kEverything] != nil) {
        entries = [storage cookies];
        count = [entries count];
        [gKnown removeAllObjects];
        for (i = 0; i < count; i++) {
            [storage deleteCookie:[entries objectAtIndex:i]];
        }
    }
    entries = arrayOf(changes, kDeleted);
    count = [entries count];
    for (i = 0; i < count; i++) {
        NSHTTPCookie *cookie = [NSHTTPCookie cookieWithProperties:[entries objectAtIndex:i]];
        if (cookie != nil) {
            [gKnown removeObjectForKey:identityOf([entries objectAtIndex:i])];
            [storage deleteCookie:cookie];
        }
    }
    entries = arrayOf(changes, kSet);
    count = [entries count];
    for (i = 0; i < count; i++) {
        NSHTTPCookie *cookie = [NSHTTPCookie cookieWithProperties:[entries objectAtIndex:i]];
        if (cookie != nil) {
            NSDictionary *properties = plainProperties(cookie);
            [gKnown setObject:properties forKey:identityOf(properties)];
            [storage setCookie:cookie];
        }
    }
    policy = [changes objectForKey:kPolicy];
    if ([policy isKindOfClass:[NSNumber class]]) {
        [gKnownPolicy release];
        gKnownPolicy = [policy retain];
    }
    if (gKnownPolicy != nil) {
        [storage setCookieAcceptPolicy:(NSHTTPCookieAcceptPolicy)[gKnownPolicy intValue]];
    }
}

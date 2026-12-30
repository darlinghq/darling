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

#import "WKStoreInternal.h"
#import "WKStubForwarding.h"

#if __LP64__ && __BLOCKS__

static NSArray *cookieKey(NSHTTPCookie *cookie) {
    return @[cookie.domain.lowercaseString, cookie.path, cookie.name];
}

@implementation WKHTTPCookieStore {
    NSURL *_fileURL;
    NSMutableDictionary<NSArray *, NSHTTPCookie *> *_cookiesByKey;
    NSMutableDictionary<NSArray *, NSDate *> *_modificationDates;
    NSHashTable<id<WKHTTPCookieStoreObserver>> *_observers;
    BOOL _disallowCookies;
}

- (instancetype)_initWithFileURL:(NSURL *)fileURL {
    if ((self = [super init])) {
        _fileURL = [fileURL copy];
        _cookiesByKey = [NSMutableDictionary new];
        _modificationDates = [NSMutableDictionary new];
        _observers = [NSHashTable weakObjectsHashTable];
        if (_fileURL) {
            [self _readCookies];
        }
    }
    return self;
}

- (void)_readCookies {
    NSData *archive = [NSData dataWithContentsOfURL:_fileURL];
    if (!archive) {
        return;
    }
    NSSet *classes = [NSSet setWithObjects:[NSArray class], [NSDictionary class], [NSString class],
        [NSNumber class], [NSDate class], [NSURL class], nil];
    NSArray *records = [NSKeyedUnarchiver unarchivedObjectOfClasses:classes fromData:archive error:NULL];
    if (![records isKindOfClass:[NSArray class]]) {
        return;
    }
    for (id record in records) {
        if (![record isKindOfClass:[NSDictionary class]] || ![record[@"properties"] isKindOfClass:[NSDictionary class]]
            || ![record[@"modified"] isKindOfClass:[NSDate class]]) {
            continue;
        }
        NSDictionary *properties = record[@"properties"];
        if (![properties[NSHTTPCookieName] isKindOfClass:[NSString class]]
            || ![properties[NSHTTPCookieValue] isKindOfClass:[NSString class]]
            || ![properties[NSHTTPCookieDomain] isKindOfClass:[NSString class]]
            || ![properties[NSHTTPCookiePath] isKindOfClass:[NSString class]]) {
            continue;
        }
        NSHTTPCookie *cookie = [NSHTTPCookie cookieWithProperties:properties];
        if (cookie) {
            NSArray *key = cookieKey(cookie);
            _cookiesByKey[key] = cookie;
            _modificationDates[key] = record[@"modified"];
        }
    }
}

- (void)_writeCookies {
    if (!_fileURL) {
        return;
    }
    NSMutableArray *records = [NSMutableArray array];
    for (NSHTTPCookie *cookie in [self _cookies]) {
        if (!cookie.isSessionOnly) {
            NSDate *modified = _modificationDates[cookieKey(cookie)];
            [records addObject:@{@"properties": cookie.properties, @"modified": modified}];
        }
    }
    NSData *archive = [NSKeyedArchiver archivedDataWithRootObject:records requiringSecureCoding:YES error:NULL];
    NSURL *directory = [_fileURL URLByDeletingLastPathComponent];
    // Cookies are credentials: only the user may read them. The private directory also covers the
    // temporary file of the atomic write.
    NSFileManager *files = [NSFileManager defaultManager];
    NSDictionary *private = @{NSFilePosixPermissions: @0700};
    if (archive && [files createDirectoryAtURL:directory withIntermediateDirectories:YES attributes:private error:NULL]
        && [files setAttributes:private ofItemAtPath:directory.path error:NULL]
        && [archive writeToURL:_fileURL options:NSDataWritingAtomic error:NULL]) {
        [files setAttributes:@{NSFilePosixPermissions: @0600} ofItemAtPath:_fileURL.path error:NULL];
    }
}

- (void)_forgetFile {
    _fileURL = nil;
}

- (void)_notifyObservers {
    NSArray *observers;
    @synchronized (_observers) {
        observers = _observers.allObjects;
    }
    for (id<WKHTTPCookieStoreObserver> observer in observers) {
        if ([observer respondsToSelector:@selector(cookiesDidChangeInCookieStore:)]) {
            [observer cookiesDidChangeInCookieStore:self];
        }
    }
}

- (NSArray<NSHTTPCookie *> *)_cookies {
    NSDate *now = [NSDate date];
    for (NSHTTPCookie *cookie in _cookiesByKey.allValues) {
        if (cookie.expiresDate && [cookie.expiresDate compare:now] != NSOrderedDescending) {
            NSArray *key = cookieKey(cookie);
            [_cookiesByKey removeObjectForKey:key];
            [_modificationDates removeObjectForKey:key];
        }
    }
    return _cookiesByKey.allValues;
}

- (void)_deleteCookies:(NSArray<NSHTTPCookie *> *)cookies {
    BOOL changed = NO;
    for (NSHTTPCookie *cookie in cookies) {
        NSArray *key = cookieKey(cookie);
        if (_cookiesByKey[key]) {
            [_cookiesByKey removeObjectForKey:key];
            changed = YES;
        }
        [_modificationDates removeObjectForKey:key];
    }
    if (changed) {
        [self _writeCookies];
        [self _notifyObservers];
    }
}

- (void)_setCookies:(NSArray<NSHTTPCookie *> *)cookies completionHandler:(void (^)(void))handler {
    NSArray *snapshot = [cookies copy];
    dispatch_async(dispatch_get_main_queue(), ^{
        BOOL changed = NO;
        NSDate *now = [NSDate date];
        if (!_disallowCookies) {
            for (NSHTTPCookie *cookie in snapshot) {
                NSArray *key = cookieKey(cookie);
                if (cookie.expiresDate && [cookie.expiresDate compare:now] != NSOrderedDescending) {
                    changed |= _cookiesByKey[key] != nil;
                    [_cookiesByKey removeObjectForKey:key];
                } else {
                    changed |= ![_cookiesByKey[key].properties isEqualToDictionary:cookie.properties];
                    _cookiesByKey[key] = cookie;
                }
                _modificationDates[key] = _cookiesByKey[key] ? now : nil;
            }
        }
        if (!_disallowCookies && snapshot.count) {
            [self _writeCookies];
        }
        if (changed) {
            [self _notifyObservers];
        }
        if (handler) {
            handler();
        }
    });
}

- (void)setCookie:(NSHTTPCookie *)cookie completionHandler:(void (^)(void))handler {
    [self _setCookies:@[cookie] completionHandler:handler];
}

- (void)setCookies:(NSArray<NSHTTPCookie *> *)cookies completionHandler:(void (^)(void))handler {
    [self _setCookies:cookies completionHandler:handler];
}

- (void)getAllCookies:(void (^)(NSArray<NSHTTPCookie *> *))handler {
    dispatch_async(dispatch_get_main_queue(), ^{ handler([self _cookies]); });
}

- (void)deleteCookie:(NSHTTPCookie *)cookie completionHandler:(void (^)(void))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        [self _deleteCookies:@[cookie]];
        if (handler) {
            handler();
        }
    });
}

- (void)addObserver:(id<WKHTTPCookieStoreObserver>)observer {
    @synchronized (_observers) {
        [_observers addObject:observer];
    }
}

- (void)removeObserver:(id<WKHTTPCookieStoreObserver>)observer {
    @synchronized (_observers) {
        [_observers removeObject:observer];
    }
}

- (void)setCookiePolicy:(WKCookiePolicy)policy completionHandler:(void (^)(void))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        _disallowCookies = policy == WKCookiePolicyDisallow;
        if (handler) {
            handler();
        }
    });
}

- (void)getCookiePolicy:(void (^)(WKCookiePolicy))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        handler(_disallowCookies ? WKCookiePolicyDisallow : WKCookiePolicyAllow);
    });
}

- (void)_removeCookiesForDomains:(NSSet<NSString *> *)domains {
    NSMutableArray *cookies = [NSMutableArray array];
    for (NSHTTPCookie *cookie in [self _cookies]) {
        if ([domains containsObject:cookie.domain.lowercaseString]) {
            [cookies addObject:cookie];
        }
    }
    [self _deleteCookies:cookies];
}

- (void)_removeCookiesModifiedSince:(NSDate *)date {
    NSMutableArray *cookies = [NSMutableArray array];
    for (NSHTTPCookie *cookie in [self _cookies]) {
        NSDate *modified = _modificationDates[cookieKey(cookie)];
        if (modified && [modified compare:date] != NSOrderedAscending) {
            [cookies addObject:cookie];
        }
    }
    [self _deleteCookies:cookies];
}

@end

#else

#pragma clang diagnostic ignored "-Wincomplete-implementation"

@implementation WKHTTPCookieStore
WK_FORWARD_UNIMPLEMENTED_SELECTORS
@end

#endif

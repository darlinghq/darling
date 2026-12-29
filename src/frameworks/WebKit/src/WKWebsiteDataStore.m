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

#import <WebKit/WKWebsiteDataStore.h>
#import <WebKit/WKError.h>
#import "WKStoreInternal.h"
#import "WKStubForwarding.h"

// The new implementation is 64-bit only, like WebKit2 on macOS; the 32-bit slice keeps the stub.
#if __LP64__

NSString * const WKWebsiteDataTypeFetchCache = @"WKWebsiteDataTypeFetchCache";
NSString * const WKWebsiteDataTypeDiskCache = @"WKWebsiteDataTypeDiskCache";
NSString * const WKWebsiteDataTypeMemoryCache = @"WKWebsiteDataTypeMemoryCache";
NSString * const WKWebsiteDataTypeOfflineWebApplicationCache = @"WKWebsiteDataTypeOfflineWebApplicationCache";
NSString * const WKWebsiteDataTypeCookies = @"WKWebsiteDataTypeCookies";
NSString * const WKWebsiteDataTypeSessionStorage = @"WKWebsiteDataTypeSessionStorage";
NSString * const WKWebsiteDataTypeLocalStorage = @"WKWebsiteDataTypeLocalStorage";
NSString * const WKWebsiteDataTypeWebSQLDatabases = @"WKWebsiteDataTypeWebSQLDatabases";
NSString * const WKWebsiteDataTypeIndexedDBDatabases = @"WKWebsiteDataTypeIndexedDBDatabases";
NSString * const WKWebsiteDataTypeServiceWorkerRegistrations = @"WKWebsiteDataTypeServiceWorkerRegistrations";
NSString * const WKWebsiteDataTypeFileSystem = @"WKWebsiteDataTypeFileSystem";

static NSMutableDictionary<NSUUID *, WKWebsiteDataStore *> *identifiedStores(void) {
    static NSMutableDictionary *stores;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ stores = [NSMutableDictionary new]; });
    return stores;
}

static NSURL *websiteDataDirectory(void) {
    NSURL *library = [[[NSFileManager defaultManager] URLsForDirectory:NSLibraryDirectory
        inDomains:NSUserDomainMask] firstObject];
    return [library URLByAppendingPathComponent:@"WebKit/WebsiteData" isDirectory:YES];
}

static NSURL *identifiedDirectory(NSUUID *identifier) {
    NSURL *stores = [websiteDataDirectory() URLByAppendingPathComponent:@"Stores" isDirectory:YES];
    return [stores URLByAppendingPathComponent:identifier.UUIDString isDirectory:YES];
}

@implementation WKWebsiteDataStore {
    BOOL _persistent;
    WKHTTPCookieStore *_httpCookieStore;
    NSUUID *_identifier;
    NSUUID *_transientIdentifier;
}

@synthesize identifier = _identifier;

+ (WKWebsiteDataStore *)defaultDataStore {
    static WKWebsiteDataStore *store;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        store = [[WKWebsiteDataStore alloc] _initPersistent:YES identifier:nil
            directory:websiteDataDirectory()];
    });
    return store;
}

+ (WKWebsiteDataStore *)nonPersistentDataStore {
    return [[WKWebsiteDataStore alloc] _initPersistent:NO identifier:nil directory:nil];
}

+ (WKWebsiteDataStore *)dataStoreForIdentifier:(NSUUID *)identifier {
    return [self _storeForIdentifier:identifier];
}

+ (WKWebsiteDataStore *)_storeForIdentifier:(NSUUID *)identifier {
    if (!identifier) {
        [NSException raise:NSInvalidArgumentException format:@"A persistent website data store needs an identifier."];
    }
    NSMutableDictionary *stores = identifiedStores();
    @synchronized (stores) {
        WKWebsiteDataStore *store = stores[identifier];
        if (!store) {
            store = [[WKWebsiteDataStore alloc] _initPersistent:YES identifier:identifier directory:identifiedDirectory(identifier)];
            stores[identifier] = store;
        }
        return store;
    }
}

+ (void)fetchAllDataStoreIdentifiers:(void (^)(NSArray<NSUUID *> *))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        NSMutableDictionary *stores = identifiedStores();
        NSMutableSet *identifiers;
        @synchronized (stores) {
            identifiers = [NSMutableSet setWithArray:stores.allKeys];
        }
        NSURL *directory = [websiteDataDirectory() URLByAppendingPathComponent:@"Stores" isDirectory:YES];
        NSArray *entries = [[NSFileManager defaultManager] contentsOfDirectoryAtURL:directory
            includingPropertiesForKeys:nil options:0 error:NULL];
        for (NSURL *entry in entries) {
            NSUUID *identifier = [[NSUUID alloc] initWithUUIDString:entry.lastPathComponent];
            if (identifier) {
                [identifiers addObject:identifier];
            }
        }
        handler(identifiers.allObjects);
    });
}

+ (void)removeDataStoreForIdentifier:(NSUUID *)identifier completionHandler:(void (^)(NSError *))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        NSMutableDictionary *stores = identifiedStores();
        NSError *error = nil;
        WKWebsiteDataStore *store = nil;
        @synchronized (stores) {
            NSURL *directory = identifiedDirectory(identifier);
            if (!identifier || !directory) {
                error = [NSError errorWithDomain:WKErrorDomain code:WKErrorUnknown userInfo:nil];
            } else {
                [[NSFileManager defaultManager] removeItemAtURL:directory error:&error];
                if ([error.domain isEqualToString:NSCocoaErrorDomain] && error.code == NSFileNoSuchFileError) {
                    error = nil;
                }
                if (!error) {
                    store = stores[identifier];
                    [stores removeObjectForKey:identifier];
                    if (store) {
                        [store->_httpCookieStore _forgetFile];
                    }
                }
            }
        }
        if (store) {
            [store->_httpCookieStore _removeCookiesModifiedSince:[NSDate distantPast]];
        }
        if (handler) {
            handler(error);
        }
    });
}

- (instancetype)_initPersistent:(BOOL)persistent identifier:(NSUUID *)identifier directory:(NSURL *)directory {
    if ((self = [super init])) {
        _persistent = persistent;
        _identifier = [identifier copy];
        _transientIdentifier = persistent ? nil : [NSUUID UUID];
        NSURL *file = [directory URLByAppendingPathComponent:@"DarlingCookies.archive" isDirectory:NO];
        _httpCookieStore = [[WKHTTPCookieStore alloc] _initWithFileURL:file];
    }
    return self;
}

+ (BOOL)supportsSecureCoding { return YES; }

- (void)encodeWithCoder:(NSCoder *)coder {
    [coder encodeBool:_persistent && !_identifier forKey:@"isDefaultDataStore"];
    [coder encodeObject:_identifier forKey:@"identifier"];
}

- (instancetype)initWithCoder:(NSCoder *)coder {
    if ([coder decodeBoolForKey:@"isDefaultDataStore"]) {
        return [WKWebsiteDataStore defaultDataStore];
    }
    NSUUID *identifier = [coder decodeObjectOfClass:[NSUUID class] forKey:@"identifier"];
    return identifier ? [WKWebsiteDataStore _storeForIdentifier:identifier] : [WKWebsiteDataStore nonPersistentDataStore];
}

- (BOOL)isPersistent { return _persistent; }
- (NSUUID *)_runnerDataStoreIdentifier { return _identifier ?: _transientIdentifier; }
- (WKHTTPCookieStore *)httpCookieStore { return _httpCookieStore; }

+ (NSSet<NSString *> *)allWebsiteDataTypes {
    return [NSSet setWithObjects:WKWebsiteDataTypeFetchCache, WKWebsiteDataTypeDiskCache, WKWebsiteDataTypeMemoryCache,
        WKWebsiteDataTypeCookies, WKWebsiteDataTypeSessionStorage, WKWebsiteDataTypeLocalStorage,
        WKWebsiteDataTypeWebSQLDatabases, WKWebsiteDataTypeIndexedDBDatabases,
        WKWebsiteDataTypeServiceWorkerRegistrations, WKWebsiteDataTypeFileSystem, nil];
}

- (void)fetchDataRecordsOfTypes:(NSSet<NSString *> *)dataTypes completionHandler:(void (^)(NSArray<WKWebsiteDataRecord *> *))handler {
    BOOL includeCookies = [dataTypes containsObject:WKWebsiteDataTypeCookies];
    dispatch_async(dispatch_get_main_queue(), ^{
        NSMutableArray<WKWebsiteDataRecord *> *records = [NSMutableArray array];
        if (includeCookies) {
            NSMutableDictionary<NSString *, NSMutableSet<NSString *> *> *domainsByName = [NSMutableDictionary dictionary];
            for (NSHTTPCookie *cookie in [_httpCookieStore _cookies]) {
                NSString *domain = cookie.domain.lowercaseString;
                // GUESS: use the cookie host when no public suffix service is available here.
                NSString *name = [domain hasPrefix:@"."] ? [domain substringFromIndex:1] : domain;
                NSMutableSet *domains = domainsByName[name];
                if (!domains) {
                    domains = [NSMutableSet set];
                    domainsByName[name] = domains;
                }
                [domains addObject:domain];
            }
            NSSet *types = [NSSet setWithObject:WKWebsiteDataTypeCookies];
            for (NSString *name in domainsByName) {
                [records addObject:[[WKWebsiteDataRecord alloc] _initWithDisplayName:name
                    types:types cookieDomains:domainsByName[name]]];
            }
        }
        handler([records copy]);
    });
}

- (void)removeDataOfTypes:(NSSet<NSString *> *)dataTypes forDataRecords:(NSArray<WKWebsiteDataRecord *> *)dataRecords completionHandler:(void (^)(void))handler {
    BOOL removeCookies = [dataTypes containsObject:WKWebsiteDataTypeCookies];
    NSMutableSet *domains = [NSMutableSet set];
    if (removeCookies) {
        for (WKWebsiteDataRecord *record in dataRecords) {
            [domains unionSet:record.cookieDomains];
        }
    }
    dispatch_async(dispatch_get_main_queue(), ^{
        if (removeCookies) {
            [_httpCookieStore _removeCookiesForDomains:domains];
        }
        handler();
    });
}

- (void)removeDataOfTypes:(NSSet<NSString *> *)dataTypes modifiedSince:(NSDate *)date completionHandler:(void (^)(void))handler {
    BOOL removeCookies = [dataTypes containsObject:WKWebsiteDataTypeCookies];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (removeCookies) {
            [_httpCookieStore _removeCookiesModifiedSince:date];
        }
        handler();
    });
}

- (void)fetchDataOfTypes:(NSSet<NSString *> *)dataTypes completionHandler:(void (^)(NSData *, NSError *))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        handler(nil, [NSError errorWithDomain:WKErrorDomain code:WKErrorUnknown userInfo:nil]);
    });
}

- (void)restoreData:(NSData *)data completionHandler:(void (^)(NSError *))handler {
    dispatch_async(dispatch_get_main_queue(), ^{
        handler([NSError errorWithDomain:WKErrorDomain code:WKErrorUnknown userInfo:nil]);
    });
}

@end

#else

// The properties and methods of the public headers have no implementation in the 32-bit stub.
#pragma clang diagnostic ignored "-Wobjc-property-implementation"
#pragma clang diagnostic ignored "-Wincomplete-implementation"
#pragma clang diagnostic ignored "-Wprotocol"

@implementation WKWebsiteDataStore

WK_FORWARD_UNIMPLEMENTED_SELECTORS

@end

#endif

/*
 Copyright (C) 2026 Lubos Dolezel
 Darling is free software under the GNU GPL version 3 or later.
*/

#import <Foundation/Foundation.h>

@class WKHTTPCookieStore, WKWebsiteDataRecord;

NS_ASSUME_NONNULL_BEGIN

extern NSString * const WKWebsiteDataTypeFetchCache;
extern NSString * const WKWebsiteDataTypeDiskCache;
extern NSString * const WKWebsiteDataTypeMemoryCache;
extern NSString * const WKWebsiteDataTypeOfflineWebApplicationCache;
extern NSString * const WKWebsiteDataTypeCookies;
extern NSString * const WKWebsiteDataTypeSessionStorage;
extern NSString * const WKWebsiteDataTypeLocalStorage;
extern NSString * const WKWebsiteDataTypeWebSQLDatabases;
extern NSString * const WKWebsiteDataTypeIndexedDBDatabases;
extern NSString * const WKWebsiteDataTypeServiceWorkerRegistrations;
extern NSString * const WKWebsiteDataTypeFileSystem;

@interface WKWebsiteDataStore : NSObject <NSSecureCoding>

- (instancetype)init NS_UNAVAILABLE;
+ (instancetype)new NS_UNAVAILABLE;

@property (class, nonatomic, readonly) WKWebsiteDataStore *defaultDataStore;
+ (WKWebsiteDataStore *)nonPersistentDataStore;

@property (nonatomic, readonly, getter=isPersistent) BOOL persistent;
@property (nonatomic, readonly) WKHTTPCookieStore *httpCookieStore API_AVAILABLE(macos(10.13), ios(11.0));
@property (nonatomic, readonly, nullable) NSUUID *identifier API_AVAILABLE(macos(14.0), ios(17.0));
@property (nullable, nonatomic, copy) NSArray *proxyConfigurations API_AVAILABLE(macos(14.0), ios(17.0));

+ (WKWebsiteDataStore *)dataStoreForIdentifier:(NSUUID *)identifier API_AVAILABLE(macos(14.0), ios(17.0));

+ (NSSet<NSString *> *)allWebsiteDataTypes;

#if __BLOCKS__
+ (void)removeDataStoreForIdentifier:(NSUUID *)identifier completionHandler:(void (^)(NSError * _Nullable))completionHandler API_AVAILABLE(macos(14.0), ios(17.0));
+ (void)fetchAllDataStoreIdentifiers:(void (^)(NSArray<NSUUID *> *))completionHandler API_AVAILABLE(macos(14.0), ios(17.0));
- (void)fetchDataOfTypes:(NSSet<NSString *> *)dataTypes completionHandler:(void (^)(NSData * _Nullable, NSError * _Nullable))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));
- (void)restoreData:(NSData *)data completionHandler:(void (^)(NSError * _Nullable))completionHandler API_AVAILABLE(macos(26.0), ios(26.0));
- (void)fetchDataRecordsOfTypes:(NSSet<NSString *> *)dataTypes completionHandler:(void (^)(NSArray<WKWebsiteDataRecord *> *))completionHandler;
- (void)removeDataOfTypes:(NSSet<NSString *> *)dataTypes forDataRecords:(NSArray<WKWebsiteDataRecord *> *)dataRecords completionHandler:(void (^)(void))completionHandler;
- (void)removeDataOfTypes:(NSSet<NSString *> *)websiteDataTypes modifiedSince:(NSDate *)date completionHandler:(void (^)(void))completionHandler;

#endif

@end

NS_ASSUME_NONNULL_END

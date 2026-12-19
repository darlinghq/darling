/*
 This file is part of Darling.

 Copyright (C) 2026 Darling developers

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

#ifndef _CORESPOTLIGHT_CSSEARCHABLEINDEX_H_
#define _CORESPOTLIGHT_CSSEARCHABLEINDEX_H_

#import <CoreSpotlight/CSBase.h>
#import <CoreSpotlight/CSSearchableItem.h>

NS_ASSUME_NONNULL_BEGIN

CORESPOTLIGHT_EXPORT NSString * const CSIndexErrorDomain CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE;

typedef NS_ENUM(NSInteger, CSIndexErrorCode) {
    CSIndexErrorCodeUnknownError = -1,
    CSIndexErrorCodeIndexUnavailableError = -1000,
    CSIndexErrorCodeInvalidItemError = -1001,
    CSIndexErrorCodeInvalidClientStateError = -1002,
    CSIndexErrorCodeRemoteConnectionError = -1003,
    CSIndexErrorCodeQuotaExceeded = -1004,
    CSIndexErrorCodeIndexingUnsupported = -1005,
    CSIndexErrorCodeMismatchedClientState = -1006,
} CS_AVAILABLE(10_13, 9_0) CS_TVOS_UNAVAILABLE;

@protocol CSSearchableIndexDelegate;

CS_CLASS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@interface CSSearchableIndex : NSObject
{
@private
    id<CSSearchableIndexDelegate> _indexDelegate;
    NSString *_name;
    NSFileProtectionType _protectionClass;
    id _store;
}

@property (weak, nullable) id<CSSearchableIndexDelegate> indexDelegate;

+ (BOOL)isIndexingAvailable;
+ (instancetype)defaultSearchableIndex;

- (instancetype)initWithName:(NSString *)name;
- (instancetype)initWithName:(NSString *)name protectionClass:(nullable NSFileProtectionType)protectionClass;

- (void)indexSearchableItems:(NSArray<CSSearchableItem *> *)items
           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler;
- (void)deleteSearchableItemsWithIdentifiers:(NSArray<NSString *> *)identifiers
                           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler;
- (void)deleteSearchableItemsWithDomainIdentifiers:(NSArray<NSString *> *)domainIdentifiers
                                 completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler;
- (void)deleteAllSearchableItemsWithCompletionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler;

@end

CS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@interface CSSearchableIndex (CSOptionalBatching)

- (void)beginIndexBatch;
- (void)endIndexBatchWithExpectedClientState:(nullable NSData *)expectedClientState
                              newClientState:(NSData *)newClientState
                           completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler NS_SWIFT_NAME(endIndexBatch(expectedClientState:newClientState:completionHandler:)) API_AVAILABLE(macos(15.0), ios(18.0));
- (void)endIndexBatchWithClientState:(NSData *)clientState
                   completionHandler:(void (^ __nullable)(NSError * __nullable error))completionHandler;
- (void)fetchLastClientStateWithCompletionHandler:(void (^)(NSData * __nullable clientState, NSError * __nullable error))completionHandler;

@end

CS_AVAILABLE(10_13, 9_0)
CS_TVOS_UNAVAILABLE
@protocol CSSearchableIndexDelegate <NSObject>

@required
- (void)searchableIndex:(CSSearchableIndex *)searchableIndex reindexAllSearchableItemsWithAcknowledgementHandler:(void (^)(void))acknowledgementHandler;
- (void)searchableIndex:(CSSearchableIndex *)searchableIndex reindexSearchableItemsWithIdentifiers:(NSArray<NSString *> *)identifiers acknowledgementHandler:(void (^)(void))acknowledgementHandler;

@optional
- (void)searchableIndexDidThrottle:(CSSearchableIndex *)searchableIndex;
- (void)searchableIndexDidFinishThrottle:(CSSearchableIndex *)searchableIndex;
- (nullable NSData *)dataForSearchableIndex:(CSSearchableIndex *)searchableIndex itemIdentifier:(NSString *)itemIdentifier typeIdentifier:(NSString *)typeIdentifier error:(out NSError ** __nullable)outError CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
- (nullable NSURL *)fileURLForSearchableIndex:(CSSearchableIndex *)searchableIndex itemIdentifier:(NSString *)itemIdentifier typeIdentifier:(NSString *)typeIdentifier inPlace:(BOOL)inPlace error:(out NSError ** __nullable)outError CS_AVAILABLE(10_13, 11_0) CS_TVOS_UNAVAILABLE;
- (void)searchableItemsForIdentifiers:(NSArray<NSString *> *)identifiers searchableItemsHandler:(void (^)(NSArray<CSSearchableItem *> *items))searchableItemsHandler NS_AVAILABLE(15_4, 18_4);
- (void)searchableItemsDidUpdate:(NSArray<CSSearchableItem *> *)items NS_AVAILABLE(15_4, 18_4);

@end

NS_ASSUME_NONNULL_END

#endif /* _CORESPOTLIGHT_CSSEARCHABLEINDEX_H_ */
